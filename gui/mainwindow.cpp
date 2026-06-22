#include "mainwindow.h"
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QSplitter>
#include <QStatusBar>
#include <QFileDialog>
#include <QTextStream>
#include <QDir>
#include <QFileInfo>
MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    m_pythonManager = new PythonManager(this);
    setupUi();
    setupConnections();
}

MainWindow::~MainWindow()
{
    if (m_playTimer && m_playTimer->isActive()) {
        m_playTimer->stop();
    }
    m_pythonManager->stop();
}

void MainWindow::setupUi()
{
    setWindowTitle(QStringLiteral("车流量检测系统"));
    resize(1200, 750);

    // 中央组件
    auto *central = new QWidget(this);
    auto *mainLayout = new QHBoxLayout(central);
    mainLayout->setContentsMargins(6, 6, 6, 6);
    mainLayout->setSpacing(6);

    // 左侧：ControlPanel
    m_controlPanel = new ControlPanel();
    m_controlPanel->setFixedWidth(220);
    mainLayout->addWidget(m_controlPanel);

    // 中央：FrameView
    m_frameView = new FrameView();
    mainLayout->addWidget(m_frameView, 1);

    // 右侧：StatsPanel
    m_statsPanel = new StatsPanel();
    m_statsPanel->setFixedWidth(180);
    mainLayout->addWidget(m_statsPanel);

    setCentralWidget(central);

    // 状态栏
    m_statusLabel = new QLabel(QStringLiteral("就绪"));
    m_frameLabel = new QLabel(QStringLiteral("--"));
    statusBar()->addWidget(m_statusLabel, 1);
    statusBar()->addPermanentWidget(m_frameLabel);

    // 播放定时器
    m_playTimer = new QTimer(this);
}

void MainWindow::setupConnections()
{
    // ControlPanel → MainWindow
    connect(m_controlPanel, &ControlPanel::folderSelected, this, [this](const QString &path) {
        m_imageFolder = path;
        m_hasFolderSelected = true;
        scanImageFolder();
        updateStatus(QStringLiteral("已选择文件夹: %1 (%2 张图片)")
                     .arg(path).arg(m_imageFiles.size()));
    });

    connect(m_controlPanel, &ControlPanel::scriptLoaded, this, [this](const QString &path) {
        m_pythonManager->loadScript(path);
        updateStatus(QStringLiteral("已加载检测代码: %1").arg(path));
    });

    connect(m_controlPanel, &ControlPanel::venvLoaded, this, [this](const QString &path) {
        m_pythonManager->setVenv(path);
        updateStatus(QStringLiteral("已加载虚拟环境: %1").arg(path));
    });

    connect(m_controlPanel, &ControlPanel::playPauseClicked, this, &MainWindow::onPlayPause);
    connect(m_controlPanel, &ControlPanel::stopClicked, this, &MainWindow::onStop);
    connect(m_controlPanel, &ControlPanel::seekRelative, this, &MainWindow::onSeekRelative);
    connect(m_controlPanel, &ControlPanel::fpsChanged, this, &MainWindow::onFpsChanged);
    connect(m_controlPanel, &ControlPanel::exportCsvClicked, this, &MainWindow::onExportCsv);

    // 检测线滑块 → FrameView 实时预览
    connect(m_controlPanel, &ControlPanel::linePositionChanged, this, [this](int val) {
        m_frameView->setVirtualLine(val / 100.0);
    });

    // PythonManager → MainWindow
    connect(m_pythonManager, &PythonManager::frameReady, this, &MainWindow::onFrameReady);
    connect(m_pythonManager, &PythonManager::logMessage, this, &MainWindow::onProcessLog);
    connect(m_pythonManager, &PythonManager::processError, this, &MainWindow::onProcessError);
    connect(m_pythonManager, &PythonManager::processExited, this, &MainWindow::onProcessExited);

    // 播放定时器
    connect(m_playTimer, &QTimer::timeout, this, &MainWindow::onTimerTick);
}

void MainWindow::scanImageFolder()
{
    m_imageFiles.clear();
    QDir dir(m_imageFolder);
    QStringList filters;
    filters << QStringLiteral("*.jpg") << QStringLiteral("*.jpeg")
            << QStringLiteral("*.png") << QStringLiteral("*.bmp");
    dir.setNameFilters(filters);
    dir.setSorting(QDir::Name);
    QFileInfoList list = dir.entryInfoList(QDir::Files, QDir::Name);
    for (const auto &fi : list) {
        m_imageFiles.append(fi.absoluteFilePath());
    }
    m_playIndex = 0;
}

void MainWindow::onPlayPause()
{
    if (!m_hasFolderSelected) return;

    if (m_playTimer->isActive()) {
        // 暂停
        m_playTimer->stop();
        m_controlPanel->setPlaying(false);
        // QProcess 不停止，Python 继续在后台推帧
    } else {
        // 开始播放
        if (m_playIndex == 0 && m_pythonManager->hasScript()) {
            // 首次播放且有检测代码 → 启动 QProcess
            m_pythonManager->setImageFolder(m_imageFolder);
            m_pythonManager->setThreshold(m_controlPanel->threshold());
            m_pythonManager->setLine(m_controlPanel->linePosition());
            m_pythonManager->start();
            m_detectionMode = true;
        }

        // 立即显示首帧，不等定时器
        if (!m_detectionMode) {
            displayCurrentFrame();
        }
        m_controlPanel->setFrameInfo(m_playIndex + 1,
            m_detectionMode ? m_pythonManager->frameCount() : m_imageFiles.size());

        int fps = m_controlPanel->fps();
        m_playTimer->start(1000 / fps);
        m_controlPanel->setPlaying(true);
        m_controlPanel->setCanStop(true);
        m_stopState = STOP_IDLE;
    }
}

void MainWindow::onStop()
{
    if (m_pythonManager->hasScript() && m_stopState == STOP_IDLE) {
        // 第一步：清 py 和检测数据
        m_playTimer->stop();
        m_pythonManager->stop();
        m_detectionMode = false;
        m_playIndex = 0;
        m_controlPanel->setPlaying(false);
        m_controlPanel->setCanStop(true);  // 停止按钮仍可用（第二步）
        m_statsPanel->clear();
        m_frameView->clear();
        m_stopState = STOP_CLEARED_PY;
        updateStatus(QStringLiteral("检测已停止，Python 已卸载。再次按停止清空文件夹"));
    } else {
        // 第二步（或无 py）：清空文件夹
        enterInitialState();
        updateStatus(QStringLiteral("就绪"));
    }
}

void MainWindow::onSeekRelative(int delta)
{
    if (m_detectionMode) {
        m_pythonManager->seekRelative(delta);
        m_playIndex = m_pythonManager->currentFrame();
    } else {
        m_playIndex = qBound(0, m_playIndex + delta, m_imageFiles.size() - 1);
        displayCurrentFrame();
    }
    m_controlPanel->setFrameInfo(m_playIndex, m_detectionMode
                                 ? m_pythonManager->frameCount() : m_imageFiles.size());
}

void MainWindow::onFpsChanged(int fps)
{
    if (m_playTimer->isActive()) {
        m_playTimer->start(1000 / fps);
    }
}

void MainWindow::onExportCsv()
{
    QString defaultPath = QDir::currentPath() + QStringLiteral("/traffic_stats.csv");
    QString path = QFileDialog::getSaveFileName(this,
        QStringLiteral("导出 CSV"), defaultPath,
        QStringLiteral("CSV 文件 (*.csv)"));
    if (path.isEmpty()) return;

    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        updateStatus(QStringLiteral("导出失败: 无法写入文件"));
        return;
    }

    QTextStream out(&file);
    out.setCodec("UTF-8");
    // BOM for Excel compatibility
    out << "\xEF\xBB\xBF";
    out << QStringLiteral("帧号,总车流量,上行,下行,小汽车,公交车,卡车,摩托车\n");

    const auto &allFrames = m_pythonManager->frames();
    if (allFrames.empty()) {
        out << QStringLiteral("(无检测数据)\n");
    } else {
        for (const auto &f : allFrames) {
            const auto &s = f.stats;
            out << f.frameIndex << ","
                << s.total << ","
                << s.up << ","
                << s.down << ","
                << s.byClass.value(QStringLiteral("car"), 0) << ","
                << s.byClass.value(QStringLiteral("bus"), 0) << ","
                << s.byClass.value(QStringLiteral("truck"), 0) << ","
                << s.byClass.value(QStringLiteral("motorcycle"), 0) << "\n";
        }
    }

    out.flush();
    file.close();
    updateStatus(QStringLiteral("CSV 已导出到: %1 (%2 帧)")
                 .arg(path).arg(allFrames.size()));
}

void MainWindow::onTimerTick()
{
    if (m_detectionMode) {
        // 检测模式：从 PythonManager 读取最新可用帧
        int total = m_pythonManager->frameCount();
        if (total == 0) return;  // 还没收到帧

        if (m_playIndex < total) {
            m_playIndex++;
        } else {
            m_playIndex = total;  // 追到最新帧
        }
        m_controlPanel->setFrameInfo(m_playIndex, total);
    } else {
        // 观图模式：先加索引再显示，首帧已在 onPlayPause 中显示
        m_playIndex++;
        if (m_playIndex >= m_imageFiles.size()) {
            m_playIndex = m_imageFiles.size() - 1;
            m_playTimer->stop();
            m_controlPanel->setPlaying(false);
            m_controlPanel->setCanStop(false);
            return;
        }
        displayCurrentFrame();
        m_controlPanel->setFrameInfo(m_playIndex + 1, m_imageFiles.size());
    }
}

void MainWindow::onFrameReady(const FrameData &frame)
{
    m_frameView->showFrame(currentImagePath(), frame.vehicles);
    m_statsPanel->updateStats(frame.stats);
}

void MainWindow::onProcessLog(const QString &msg)
{
    updateStatus(msg);
}

void MainWindow::onProcessError(const QString &msg)
{
    updateStatus(msg);
}

void MainWindow::onProcessExited()
{
    if (m_detectionMode) {
        m_detectionMode = false;
        if (m_playTimer->isActive()) {
            m_playTimer->stop();
            m_controlPanel->setPlaying(false);
        }
        updateStatus(QStringLiteral("Python 进程退出，检测模式终止"));
    }
}

void MainWindow::displayCurrentFrame()
{
    if (m_playIndex >= 0 && m_playIndex < m_imageFiles.size()) {
        m_frameView->showImage(m_imageFiles[m_playIndex]);
    }
}

QString MainWindow::currentImagePath() const
{
    if (m_detectionMode && m_pythonManager->currentFrame() < m_imageFiles.size()) {
        return m_imageFiles[m_pythonManager->currentFrame()];
    }
    if (m_playIndex < m_imageFiles.size()) {
        return m_imageFiles[m_playIndex];
    }
    return QString();
}

void MainWindow::updateStatus(const QString &msg)
{
    m_statusLabel->setText(msg);
}

void MainWindow::enterInitialState()
{
    m_playTimer->stop();
    m_pythonManager->stop();
    m_detectionMode = false;
    m_imageFolder.clear();
    m_imageFiles.clear();
    m_playIndex = 0;
    m_hasFolderSelected = false;
    m_stopState = STOP_IDLE;
    m_controlPanel->setPlaying(false);
    m_controlPanel->setCanStop(false);
    m_frameView->clear();
    m_statsPanel->clear();
    m_frameLabel->setText(QStringLiteral("--"));
}
