#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QTimer>
#include <QLabel>
#include <QStringList>
#include <QImage>
#include <QMap>
#include <QSet>
#include "controlpanel.h"
#include "frameview.h"
#include "statspanel.h"
#include "pythonmanager.h"
#include "protocol.h"

// 前向声明 OpenCV 类型，避免头文件依赖
namespace cv { class VideoCapture; }

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = 0);
    ~MainWindow();

private slots:
    void onPlayPause();
    void onStop();
    void onRun();
    void onToggleView();
    void onSeekRelative(int delta);
    void onFpsChanged(int fps);
    void onExportCsv();
    void onTimerTick();
    void onFrameReady(const FrameData &frame);
    void onProcessLog(const QString &msg);
    void onProcessError(const QString &msg);
    void onProcessExited(int exitCode);

private:
    // 子组件
    ControlPanel *m_controlPanel;
    FrameView *m_frameView;
    StatsPanel *m_statsPanel;
    PythonManager *m_pythonManager;

    // 状态栏
    QLabel *m_statusLabel;
    QLabel *m_frameLabel;

    // 播放
    QTimer *m_playTimer;
    QString m_imageFolder;
    QVector<QString> m_imageFiles;   // 文件夹内图片路径列表
    QString m_videoPath;              // 视频文件路径（空 = 图片模式）
    cv::VideoCapture *m_videoCap = nullptr; // 视频解码器
    QString m_frameCacheDir;                // 临时帧缓存目录（视频帧存为 JPEG）
    int m_videoTotalFrames = 0;       // 视频总帧数
    int m_playIndex = 0;             // 观图模式下的播放索引
    bool m_detectionMode = false;    // 是否处于检测模式
    bool m_renderingMode = false;  // false=原帧, true=渲染帧
    bool m_hasFolderSelected = false;
    bool m_isVideoMode = false;      // 当前是否视频模式

    // 错误日志
    QStringList m_errorLog;

    // 停止两步状态
    enum StopState { STOP_IDLE, STOP_CLEARED_PY };
    StopState m_stopState = STOP_IDLE;

    // 静止车辆过滤：trackId → 上次中心点 & 连续静止帧数
    QMap<int, QPointF> m_vehicleLastCenter;
    QMap<int, int> m_vehicleStationaryFrames;
    void filterStationaryVehicles(QVector<VehicleBox> &vehicles);
    void resetStationaryTracking();

    void setupUi();
    void setupConnections();
    void scanImageFolder();
    void scanVideoFile(const QString &path);
    void closeVideo();
    int totalFrames() const;
    QImage currentFrameImage() const;
    void enterViewMode();
    void enterInitialState();
    void updateStatus(const QString &msg);
    void displayCurrentFrame();
    void refreshCurrentFrame();
    QString currentImagePath() const;
};

#endif // MAINWINDOW_H
