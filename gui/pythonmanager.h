#ifndef PYTHONMANAGER_H
#define PYTHONMANAGER_H

#include <QObject>
#include <QProcess>
#include <QMutex>
#include <QByteArray>
#include <vector>
#include "protocol.h"

class PythonManager : public QObject
{
    Q_OBJECT
public:
    explicit PythonManager(QObject *parent = 0);
    ~PythonManager();

    // 配置阶段（播放前调用）
    void loadScript(const QString &pyPath);
    void setVenv(const QString &venvPath);
    void setImageFolder(const QString &folder);
    void setVideoPath(const QString &path);
    void setThreshold(float val);
    void setLine(int y);
    void setUseGpu(bool use);

    // 播放控制
    void start(const QString &sourcePath, bool isVideo);
    void stop();     // kill QProcess，清空全部帧数据
    void clearFrames();  // 仅清空帧数据，不影响进程和配置

    // 状态查询
    bool isRunning() const;
    bool hasScript() const;
    int frameCount();
    int currentFrame();
    const std::vector<FrameData> &frames() const;

    // 帧跳转
    void seekTo(int index);
    void seekRelative(int delta);

signals:
    void frameReady(const FrameData &frame);
    void logMessage(const QString &msg);
    void processError(const QString &msg);
    void processExited(int exitCode);

private slots:
    void onReadyRead();
    void onProcessError(QProcess::ProcessError error);
    void onProcessFinished(int exitCode, QProcess::ExitStatus status);

private:
    QProcess *m_process = nullptr;
    QString m_pyPath;
    QString m_venvPath;       // 虚拟环境目录路径
    QString m_imageFolder;
    QString m_videoPath;
    float m_threshold = 0.5f;
    int m_line = 50;
    bool m_useGpu = false;

    std::vector<FrameData> m_frames;
    int m_currentFrame = 0;
    QMutex m_dataLock;
    QByteArray m_buffer;

    void consumeLine(const QByteArray &line);
    void emitFrameIfReady(int index);
};

#endif // PYTHONMANAGER_H
