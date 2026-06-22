#ifndef CONTROLPANEL_H
#define CONTROLPANEL_H

#include <QWidget>
#include <QPushButton>
#include <QSlider>
#include <QLabel>
#include <QComboBox>

class ControlPanel : public QWidget
{
    Q_OBJECT
public:
    explicit ControlPanel(QWidget *parent = 0);

    bool hasScript() const;
    QString imageFolder() const;
    float threshold() const;
    int linePosition() const;
    int fps() const;

signals:
    void folderSelected(const QString &path);
    void scriptLoaded(const QString &path);
    void venvLoaded(const QString &path);
    void playPauseClicked();
    void stopClicked();
    void seekRelative(int delta);
    void fpsChanged(int fps);
    void exportCsvClicked();
    void linePositionChanged(int val);

public slots:
    void setPlaying(bool playing);
    void setCanStop(bool can);
    void setFrameInfo(int current, int total);

private:
    QPushButton *m_folderBtn;
    QPushButton *m_scriptBtn;
    QLabel *m_scriptStatus;
    QSlider *m_thresholdSlider;
    QLabel *m_thresholdLabel;
    QSlider *m_lineSlider;
    QLabel *m_lineLabel;
    QPushButton *m_playPauseBtn;
    QPushButton *m_stopBtn;
    QPushButton *m_backBtn;
    QPushButton *m_forwardBtn;
    QComboBox *m_fpsCombo;
    QPushButton *m_exportCsvBtn;
    QLabel *m_frameInfoLabel;
    QLabel *m_venvStatus;
    QPushButton *m_venvBtn;

    bool m_playing = false;
    QString m_imageFolder;
    bool m_hasScript = false;

    void setupUi();
    void updatePlayPauseButton();
};

#endif // CONTROLPANEL_H
