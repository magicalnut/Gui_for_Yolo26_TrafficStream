#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QTimer>
#include <QLabel>
#include "controlpanel.h"
#include "frameview.h"
#include "statspanel.h"
#include "pythonmanager.h"
#include "protocol.h"

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = 0);
    ~MainWindow();

private slots:
    void onPlayPause();
    void onStop();
    void onSeekRelative(int delta);
    void onFpsChanged(int fps);
    void onExportCsv();
    void onTimerTick();
    void onFrameReady(const FrameData &frame);
    void onProcessLog(const QString &msg);
    void onProcessError(const QString &msg);
    void onProcessExited();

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
    int m_playIndex = 0;             // 观图模式下的播放索引
    bool m_detectionMode = false;    // 是否处于检测模式
    bool m_hasFolderSelected = false;

    // 停止两步状态
    enum StopState { STOP_IDLE, STOP_CLEARED_PY };
    StopState m_stopState = STOP_IDLE;

    void setupUi();
    void setupConnections();
    void scanImageFolder();
    void enterViewMode();
    void enterInitialState();
    void updateStatus(const QString &msg);
    void displayCurrentFrame();
    QString currentImagePath() const;
};

#endif // MAINWINDOW_H
