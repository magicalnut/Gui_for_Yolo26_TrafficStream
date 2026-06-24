#include "mainwindow.h"
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QSplitter>
#include <QStatusBar>
#include <QFileDialog>
#include <QTextStream>
#include <QDir>
#include <QFileInfo>
#include <QMessageBox>
#include <QCoreApplication>
#include <algorithm>
#include <utility>
#include <opencv2/opencv.hpp>
#include <opencv2/videoio.hpp>
#include <opencv2/imgproc.hpp>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    m_pythonManager = new PythonManager(this);

    // 清理上次异常退出残留的帧缓存目录
    QDir tmpDir(QDir::tempPath());
    for (const auto &name : tmpDir.entryList({QStringLiteral("sj_frames_*")}, QDir::Dirs)) {
        QDir(tmpDir.absoluteFilePath(name)).removeRecursively();
    }

    setupUi();
    setupConnections();
}

MainWindow::~MainWindow()
{
    if (m_playTimer && m_playTimer->isActive()) {
        m_playTimer->stop();
    }
    m_pythonManager->stop();
    closeVideo();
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
        // 更换文件夹时清空旧的检测数据
        if (m_detectionMode || m_pythonManager->frameCount() > 0) {
            m_playTimer->stop();
            m_pythonManager->stop();
            m_detectionMode = false;
            m_renderingMode = false;
            m_controlPanel->setDetectionRunning(false);
            m_controlPanel->setRenderingMode(false);
            m_controlPanel->setPlaying(false);
            m_statsPanel->clear();
        }

        resetStationaryTracking();
        closeVideo();

        m_imageFolder = path;
        m_isVideoMode = false;
        m_hasFolderSelected = true;
        scanImageFolder();
        displayCurrentFrame();
        updateStatus(QStringLiteral("已选择文件夹: %1 (%2 张图片)")
                     .arg(path).arg(m_imageFiles.size()));
    });

    connect(m_controlPanel, &ControlPanel::videoSelected, this, [this](const QString &path) {
        // 切换视频时清空旧数据
        if (m_detectionMode || m_pythonManager->frameCount() > 0) {
            m_playTimer->stop();
            m_pythonManager->stop();
            m_detectionMode = false;
            m_renderingMode = false;
            m_controlPanel->setDetectionRunning(false);
            m_controlPanel->setRenderingMode(false);
            m_controlPanel->setPlaying(false);
            m_statsPanel->clear();
        }

        resetStationaryTracking();
        closeVideo();

        m_isVideoMode = true;
        m_hasFolderSelected = true;
        m_imageFolder.clear();
        m_imageFiles.clear();
        scanVideoFile(path);
        m_videoPath = path;  // 必须在 scanVideoFile 之后设置，因为 scanVideoFile 内部调用 closeVideo() 会清空 m_videoPath
        displayCurrentFrame();
        updateStatus(QStringLiteral("已选择视频: %1 (%2 帧)")
                     .arg(path).arg(m_videoTotalFrames));
    });

    connect(m_controlPanel, &ControlPanel::gpuToggled, this, [this](bool on) {
        m_pythonManager->setUseGpu(on);
    });

    connect(m_controlPanel, &ControlPanel::scriptLoaded, this, [this](const QString &path) {
        m_pythonManager->loadScript(path);
        updateStatus(QStringLiteral("已加载检测代码: %1").arg(path));
    });

    connect(m_controlPanel, &ControlPanel::venvLoaded, this, [this](const QString &path) {
        m_pythonManager->setVenv(path);
        updateStatus(QStringLiteral("已加载虚拟环境: %1").arg(path));
    });

    connect(m_controlPanel, &ControlPanel::runClicked, this, &MainWindow::onRun);
    connect(m_controlPanel, &ControlPanel::toggleViewClicked, this, &MainWindow::onToggleView);
    connect(m_controlPanel, &ControlPanel::playPauseClicked, this, &MainWindow::onPlayPause);
    connect(m_controlPanel, &ControlPanel::stopClicked, this, &MainWindow::onStop);
    connect(m_controlPanel, &ControlPanel::seekRelative, this, &MainWindow::onSeekRelative);
    connect(m_controlPanel, &ControlPanel::fpsChanged, this, &MainWindow::onFpsChanged);
    connect(m_controlPanel, &ControlPanel::exportCsvClicked, this, &MainWindow::onExportCsv);

    // 检测线滑块 → FrameView 实时预览
    connect(m_controlPanel, &ControlPanel::linePositionChanged, this, [this](int val) {
        m_frameView->setVirtualLine(val / 100.0);
    });

    // 目标列表点击 → 渲染图高亮
    connect(m_statsPanel, &StatsPanel::vehicleSelected, this, [this](int trackId) {
        m_frameView->setHighlightTrackId(trackId);
        if (m_detectionMode && m_renderingMode) {
            refreshCurrentFrame();
        }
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
    } else {
        // 开始播放
        refreshCurrentFrame();
        int total = m_detectionMode ? m_pythonManager->frameCount() : totalFrames();
        m_controlPanel->setFrameInfo(m_playIndex + 1, total);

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
        m_renderingMode = false;
        m_controlPanel->setDetectionRunning(false);
        m_controlPanel->setRenderingMode(false);
        m_playIndex = 0;
        m_controlPanel->setPlaying(false);
        m_controlPanel->setCanStop(true);  // 停止按钮仍可用（第二步）
        m_statsPanel->clear();
        m_frameView->clear();
        resetStationaryTracking();
        m_stopState = STOP_CLEARED_PY;
        updateStatus(QStringLiteral("检测已停止，Python 已卸载。再次按停止清空文件夹"));
    } else {
        // 第二步（或无 py）：清空文件夹
        enterInitialState();
        updateStatus(QStringLiteral("就绪"));
    }
}

void MainWindow::onRun()
{
    if (!m_hasFolderSelected || !m_pythonManager->hasScript()) return;

    // 清空上一轮的帧数据
    m_pythonManager->clearFrames();
    m_frameView->clear();
    m_statsPanel->clear();
    m_playIndex = 0;
    resetStationaryTracking();

    m_pythonManager->setThreshold(m_controlPanel->threshold());
    m_pythonManager->setLine(m_controlPanel->linePosition());
    m_pythonManager->setUseGpu(m_controlPanel->useGpu());
    m_errorLog.clear();
    if (m_isVideoMode) {
        m_pythonManager->start(m_videoPath, true);
    } else {
        m_pythonManager->start(m_imageFolder, false);
    }
    m_detectionMode = true;
    m_controlPanel->setDetectionRunning(true);
    m_statsPanel->setParams(m_controlPanel->threshold(),
                            m_controlPanel->linePosition() / 100.0);
    updateStatus(QStringLiteral("Python 检测已启动..."));
}

void MainWindow::onToggleView()
{
    m_renderingMode = !m_renderingMode;
    m_controlPanel->setRenderingMode(m_renderingMode);
    refreshCurrentFrame();
}

void MainWindow::onSeekRelative(int delta)
{
    if (m_detectionMode) {
        int total = m_pythonManager->frameCount();
        if (total > 0) {
            int target = qBound(0, m_pythonManager->currentFrame() + delta, total - 1);
            m_pythonManager->seekTo(target);
            m_playIndex = m_pythonManager->currentFrame();
            if (!m_renderingMode) {
                displayCurrentFrame();
            }
        }
    } else {
        int total = totalFrames();
        m_playIndex = qBound(0, m_playIndex + delta, total - 1);
        displayCurrentFrame();
    }
    m_controlPanel->setFrameInfo(m_playIndex + 1, m_detectionMode
                                 ? m_pythonManager->frameCount() : totalFrames());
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
    out << QStringLiteral("Frame,Total,Up,Down,Car,Bus,Van\n");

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
                << s.byClass.value(QStringLiteral("van"), 0) << "\n";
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
        int total = m_pythonManager->frameCount();
        if (total == 0) return;

        m_playIndex++;
        if (m_playIndex >= total) {
            m_playIndex = total - 1;
            m_playTimer->stop();
            m_controlPanel->setPlaying(false);
            m_controlPanel->setCanStop(false);
            return;
        }
        refreshCurrentFrame();
        m_controlPanel->setFrameInfo(m_playIndex + 1, total);
    } else {
        m_playIndex++;
        int total = totalFrames();
        if (m_playIndex >= total) {
            m_playIndex = total - 1;
            m_playTimer->stop();
            m_controlPanel->setPlaying(false);
            m_controlPanel->setCanStop(false);
            return;
        }
        displayCurrentFrame();
        m_controlPanel->setFrameInfo(m_playIndex + 1, total);
    }
}

void MainWindow::onFrameReady(const FrameData &frame)
{
    // 过滤连续 10 帧未移动的静止车辆
    QVector<VehicleBox> filtered = frame.vehicles;
    filterStationaryVehicles(filtered);

    if (m_renderingMode) {
        m_frameView->showFrame(currentFrameImage(), filtered, frame.linePosition);
    }
    m_statsPanel->updateStats(frame.stats);
    m_statsPanel->setVehicles(filtered);
}

void MainWindow::onProcessLog(const QString &msg)
{
    m_errorLog.append(msg);
    m_frameLabel->setText(msg);
}

void MainWindow::onProcessError(const QString &msg)
{
    m_errorLog.append(msg);
    m_frameLabel->setText(msg);
}

void MainWindow::onProcessExited(int exitCode)
{
    if (!m_detectionMode) return;

    if (exitCode == 0) {
        // 正常结束：继续保持播放（已收到的帧数据仍可回放）
        m_controlPanel->setDetectionRunning(false);
        m_errorLog.clear();
        return;
    }

    // 异常退出
    m_detectionMode = false;
    m_renderingMode = false;
    m_controlPanel->setDetectionRunning(false);
    m_controlPanel->setRenderingMode(false);
    if (m_playTimer->isActive()) {
        m_playTimer->stop();
        m_controlPanel->setPlaying(false);
    }
    QString text = m_errorLog.join(QStringLiteral("\n"));
    if (text.isEmpty()) {
        text = QStringLiteral("Python 进程异常退出 (code=%1)").arg(exitCode);
    }
    QMessageBox *box = new QMessageBox(this);
    box->setWindowTitle(QStringLiteral("Python 进程异常退出"));
    box->setText(text);
    box->setAttribute(Qt::WA_DeleteOnClose);
    box->show();
    m_errorLog.clear();
}

void MainWindow::displayCurrentFrame()
{
    int total = totalFrames();
    if (m_playIndex >= 0 && m_playIndex < total) {
        m_frameView->showImage(currentFrameImage());
    }
}

void MainWindow::refreshCurrentFrame()
{
    if (m_detectionMode && m_renderingMode && m_pythonManager->frameCount() > 0) {
        int idx = qBound(0, m_playIndex, m_pythonManager->frameCount() - 1);
        m_pythonManager->seekTo(idx);
    } else {
        displayCurrentFrame();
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
    m_renderingMode = false;
    m_controlPanel->setDetectionRunning(false);
    m_controlPanel->setRenderingMode(false);
    m_imageFolder.clear();
    m_imageFiles.clear();
    closeVideo();
    m_playIndex = 0;
    m_hasFolderSelected = false;
    m_isVideoMode = false;
    m_stopState = STOP_IDLE;
    m_controlPanel->setPlaying(false);
    m_controlPanel->setCanStop(false);
    m_frameView->clear();
    m_statsPanel->clear();
    m_frameLabel->setText(QStringLiteral("--"));
    resetStationaryTracking();
}

// 静止阈值：中心点移动小于 0.1% 图像尺寸视为未移动
static const double STATIONARY_EPSILON = 0.001;
static const int STATIONARY_MAX_FRAMES = 10;

void MainWindow::filterStationaryVehicles(QVector<VehicleBox> &vehicles)
{
    for (int i = vehicles.size() - 1; i >= 0; --i) {
        const auto &v = vehicles[i];
        QPointF center(v.bbox.center());

        auto it = m_vehicleLastCenter.find(v.trackId);
        if (it != m_vehicleLastCenter.end()) {
            QPointF delta = center - it.value();
            double moved = qAbs(delta.x()) + qAbs(delta.y());
            if (moved < STATIONARY_EPSILON) {
                // 本帧未移动，累加静止计数
                int count = m_vehicleStationaryFrames.value(v.trackId, 0) + 1;
                m_vehicleStationaryFrames[v.trackId] = count;
                if (count >= STATIONARY_MAX_FRAMES) {
                    vehicles.removeAt(i);
                    // 不 continue — 仍然更新 m_vehicleLastCenter，
                    // 否则下一帧会因位置过旧导致 delta 偏大，计数器被重置，产生闪烁
                }
            } else {
                // 移动了，重置计数
                m_vehicleStationaryFrames[v.trackId] = 0;
            }
        }
        // 更新最后位置（包括已移除的静止车辆）
        m_vehicleLastCenter[v.trackId] = center;
    }

    // 清理已消失的 trackId（不在当前帧列表中的）
    // 注意：被静止过滤移除的车辆（count >= STATIONARY_MAX_FRAMES）也在此列，
    // 但不能清理 — 否则下一帧重新检测到时计数器归零，产生闪烁
    QSet<int> currentIds;
    for (const auto &v : vehicles) {
        currentIds.insert(v.trackId);
    }
    QList<int> staleIds;
    for (auto it = m_vehicleLastCenter.begin(); it != m_vehicleLastCenter.end(); ++it) {
        if (!currentIds.contains(it.key())) {
            // 静止过滤移除的车辆保留跟踪状态，只有真正消失的才清理
            if (m_vehicleStationaryFrames.value(it.key(), 0) < STATIONARY_MAX_FRAMES) {
                staleIds.append(it.key());
            }
        }
    }
    for (int id : staleIds) {
        m_vehicleLastCenter.remove(id);
        m_vehicleStationaryFrames.remove(id);
    }
}

void MainWindow::resetStationaryTracking()
{
    m_vehicleLastCenter.clear();
    m_vehicleStationaryFrames.clear();
}

void MainWindow::scanVideoFile(const QString &path)
{
    closeVideo();
    m_videoCap = new cv::VideoCapture(path.toStdString());
    if (!m_videoCap->isOpened()) {
        delete m_videoCap;
        m_videoCap = nullptr;
        m_videoTotalFrames = 0;
        return;
    }
    m_videoTotalFrames = static_cast<int>(m_videoCap->get(cv::CAP_PROP_FRAME_COUNT));
    m_playIndex = 0;

    // 创建临时帧缓存目录（帧存为 JPEG，避免巨量内存占用）
    QFileInfo fi(path);
    m_frameCacheDir = QDir::tempPath() + QStringLiteral("/sj_frames_")
                      + fi.baseName() + QStringLiteral("_")
                      + QString::number(QCoreApplication::applicationPid());
    QDir().mkpath(m_frameCacheDir);

    // 顺序解码全部帧并写入临时 JPEG
    cv::Mat mat;
    int cached = 0;
    for (int i = 0; i < m_videoTotalFrames; ++i) {
        m_videoCap->read(mat);
        if (mat.empty()) break;
        QString fpath = m_frameCacheDir + QStringLiteral("/%1.jpg")
                        .arg(i, 6, 10, QChar('0'));
        cv::imwrite(fpath.toStdString(), mat);
        ++cached;
    }
    m_videoTotalFrames = cached;
    updateStatus(QStringLiteral("已缓存 %1 帧到 %2").arg(cached).arg(m_frameCacheDir));
}

void MainWindow::closeVideo()
{
    if (m_videoCap) {
        m_videoCap->release();
        delete m_videoCap;
        m_videoCap = nullptr;
    }
    m_videoTotalFrames = 0;
    m_videoPath.clear();
    // 清理临时帧缓存目录
    if (!m_frameCacheDir.isEmpty()) {
        QDir(m_frameCacheDir).removeRecursively();
        m_frameCacheDir.clear();
    }
}

int MainWindow::totalFrames() const
{
    if (m_isVideoMode) {
        return m_videoTotalFrames;
    }
    return m_imageFiles.size();
}

QImage MainWindow::currentFrameImage() const
{
    if (m_isVideoMode) {
        // 优先从临时文件加载（选择时已全部缓存为 JPEG）
        if (!m_frameCacheDir.isEmpty() && m_playIndex >= 0 && m_playIndex < m_videoTotalFrames) {
            QString fpath = m_frameCacheDir + QStringLiteral("/%1.jpg")
                            .arg(m_playIndex, 6, 10, QChar('0'));
            QImage img(fpath);
            if (!img.isNull()) return img;
        }
        // 回退：使用 OpenCV seek（仅在缓存未就绪时）
        if (m_videoCap && m_videoCap->isOpened()) {
            if (m_playIndex >= 0 && m_playIndex < m_videoTotalFrames) {
                m_videoCap->set(cv::CAP_PROP_POS_FRAMES, m_playIndex);
                cv::Mat mat;
                m_videoCap->read(mat);
                if (!mat.empty()) {
                    cv::cvtColor(mat, mat, cv::COLOR_BGR2RGB);
                    return QImage(mat.data, mat.cols, mat.rows,
                                  static_cast<int>(mat.step),
                                  QImage::Format_RGB888).copy();
                }
            }
        }
        return QImage();
    }
    // 图片文件夹模式
    if (m_playIndex >= 0 && m_playIndex < m_imageFiles.size()) {
        return QImage(m_imageFiles[m_playIndex]);
    }
    return QImage();
}
