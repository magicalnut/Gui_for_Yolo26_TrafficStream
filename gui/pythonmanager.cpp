#include "pythonmanager.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QCoreApplication>
#include <QDir>
#include <QFile>

PythonManager::PythonManager(QObject *parent) : QObject(parent)
{

}

PythonManager::~PythonManager(){
    stop();
}

void PythonManager::loadScript(const QString &pyPath)
{
    m_pyPath = pyPath;
}

void PythonManager::setVenv(const QString &venvPath)
{
    m_venvPath = venvPath;
}

void PythonManager::setImageFolder(const QString &folder)
{
    m_imageFolder = folder;
    m_videoPath.clear();
}

void PythonManager::setVideoPath(const QString &path)
{
    m_videoPath = path;
    m_imageFolder.clear();
}

void PythonManager::setThreshold(float val)
{
    m_threshold = val;
}

void PythonManager::setLine(int y)
{
    m_line = y;
}

void PythonManager::setUseGpu(bool use)
{
    m_useGpu = use;
}

void PythonManager::start(const QString &sourcePath, bool isVideo)
{
    if (!hasScript()) {
        emit logMessage(QStringLiteral("观图模式：直接播放图片"));
        return;
    }

    if (isRunning()) return;

    if (sourcePath.isEmpty()) {
        emit processError(QStringLiteral("错误: 未选择来源。请先选择图片文件夹或视频文件。"));
        return;
    }

    m_process = new QProcess(this);
    m_process->setProcessChannelMode(QProcess::SeparateChannels);

    connect(m_process, &QProcess::readyReadStandardOutput,
            this, &PythonManager::onReadyRead);
    connect(m_process, &QProcess::readyReadStandardError,
            this, [this]() {
        // 必须消费 stderr，否则管道满会阻塞进程
        QByteArray err = m_process->readAllStandardError();
        emit logMessage(QStringLiteral("[stderr] %1").arg(QString::fromUtf8(err).trimmed()));
    });
    connect(m_process, &QProcess::errorOccurred,
            this, &PythonManager::onProcessError);
    connect(m_process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, &PythonManager::onProcessFinished);

    // 确定 Python 可执行文件路径
    QString pythonExe = QStringLiteral("python");
    if (!m_venvPath.isEmpty()) {
#ifdef Q_OS_WIN
        pythonExe = m_venvPath + QStringLiteral("/Scripts/python.exe");
#else
        pythonExe = m_venvPath + QStringLiteral("/bin/python");
#endif
        if (!QFile::exists(pythonExe)) {
            emit processError(QStringLiteral("虚拟环境 Python 不存在: %1").arg(pythonExe));
            return;
        }
    }

    // 构建命令行
    QStringList args;
    args << m_pyPath;
    if (isVideo) {
        args << QStringLiteral("--source") << sourcePath;
    } else {
        args << QStringLiteral("--folder") << sourcePath;
    }
    args << QStringLiteral("--threshold") << QString::number(m_threshold, 'f', 2)
         << QStringLiteral("--line") << QString::number(m_line)
         << QStringLiteral("--device") << (m_useGpu ? QStringLiteral("cuda") : QStringLiteral("cpu"));

    m_process->start(pythonExe, args);

    QString flag = isVideo ? QStringLiteral("--source") : QStringLiteral("--folder");
    emit logMessage(QStringLiteral("启动 Python: python %1 %2 %3 --threshold %4 --line %5 --device %6")
                    .arg(m_pyPath, flag, sourcePath)
                    .arg(m_threshold, 0, 'f', 2)
                    .arg(m_line)
                    .arg(m_useGpu ? QStringLiteral("cuda") : QStringLiteral("cpu")));
}

void PythonManager::clearFrames()
{
    QMutexLocker lock(&m_dataLock);
    m_frames.clear();
    m_currentFrame = 0;
    m_buffer.clear();
}

void PythonManager::stop()
{
    if (m_process) {
        m_process->disconnect();
        m_process->terminate();
        if (!m_process->waitForFinished(3000)) {
            m_process->kill();
            m_process->waitForFinished(1000);
        }
        m_process->deleteLater();
        m_process = nullptr;
    }

    QMutexLocker lock(&m_dataLock);
    m_frames.clear();
    m_currentFrame = 0;
    m_buffer.clear();
    // 注意：不清理 m_pyPath / m_venvPath / m_videoPath
    // 这些是持久配置，切换来源或停止不应丢失
}

bool PythonManager::isRunning() const
{
    return m_process && m_process->state() == QProcess::Running;
}

bool PythonManager::hasScript() const
{
    return !m_pyPath.isEmpty();
}

int PythonManager::frameCount()
{
    QMutexLocker lock(&m_dataLock);
    return static_cast<int>(m_frames.size());
}

int PythonManager::currentFrame()
{
    QMutexLocker lock(&m_dataLock);
    return m_currentFrame;
}

const std::vector<FrameData> &PythonManager::frames() const
{
    return m_frames;
}

void PythonManager::seekTo(int index)
{
    FrameData frame;
    bool valid = false;
    {
        QMutexLocker lock(&m_dataLock);
        if (index >= 0 && index < static_cast<int>(m_frames.size())) {
            m_currentFrame = index;
            frame = m_frames[index];
            valid = true;
        }
    }
    if (valid) {
        emit frameReady(frame);
    }
}

void PythonManager::seekRelative(int delta)
{
    seekTo(m_currentFrame + delta);
}

void PythonManager::onReadyRead()
{
    m_buffer += m_process->readAllStandardOutput();

    // 按行切分，消费完整行
    while (true) {
        int idx = m_buffer.indexOf('\n');
        if (idx < 0) break;
        QByteArray line = m_buffer.left(idx).trimmed();
        m_buffer.remove(0, idx + 1);
        if (!line.isEmpty()) {
            consumeLine(line);
        }
    }

    // 防止异常情况下 buffer 无限增长
    if (m_buffer.size() > 65536) {
        int idx = m_buffer.lastIndexOf('\n');
        m_buffer = idx >= 0 ? m_buffer.mid(idx + 1) : QByteArray();
    }
}

void PythonManager::consumeLine(const QByteArray &line)
{
    QJsonParseError err;
    QJsonDocument doc = QJsonDocument::fromJson(line, &err);
    if (err.error != QJsonParseError::NoError) {
        emit logMessage(QStringLiteral("JSON 解析错误: %1").arg(err.errorString()));
        return;
    }

    QJsonObject obj = doc.object();
    if (!Protocol::isValidFrameData(obj)) {
        emit logMessage(QStringLiteral("收到非帧数据: %1").arg(QString(line.left(100))));
        return;
    }

    FrameData frame = Protocol::parseFrameData(obj);

    QMutexLocker lock(&m_dataLock);
    m_frames.push_back(frame);
    // 首次收到帧时通知
    if (m_frames.size() == 1) {
        emit logMessage(QStringLiteral("开始接收检测数据"));
    }
}

void PythonManager::emitFrameIfReady(int index)
{
    if (index >= 0 && index < static_cast<int>(m_frames.size())) {
        emit frameReady(m_frames[index]);
    }
}

void PythonManager::onProcessError(QProcess::ProcessError error)
{
    QString msg;
    switch (error) {
    case QProcess::FailedToStart:
        msg = QStringLiteral("Python 进程启动失败，请检查 python 路径和脚本路径");
        break;
    case QProcess::Crashed:
        msg = QStringLiteral("Python 进程崩溃");
        break;
    default:
        msg = QStringLiteral("Python 进程错误: %1").arg(error);
        break;
    }
    emit processError(msg);
    emit logMessage(msg);
}

void PythonManager::onProcessFinished(int exitCode, QProcess::ExitStatus status)
{
    Q_UNUSED(status);
    emit logMessage(QStringLiteral("Python 进程退出 (code=%1)").arg(exitCode));
    emit processExited(exitCode);
}
