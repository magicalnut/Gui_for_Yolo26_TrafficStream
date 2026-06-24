#ifndef STATSPANEL_H
#define STATSPANEL_H

#include <QWidget>
#include <QLabel>
#include <QVBoxLayout>
#include <QGroupBox>
#include <QListWidget>
#include "protocol.h"

class StatsPanel : public QWidget
{
    Q_OBJECT
public:
    explicit StatsPanel(QWidget *parent = 0);

signals:
    void vehicleSelected(int trackId);

public slots:
    void updateStats(const TrafficStats &stats);
    void setVehicles(const QVector<VehicleBox> &vehicles);
    void setParams(float confidence, double linePosition);
    void clear();

private:
    QLabel *m_totalLabel;
    QLabel *m_upLabel;
    QLabel *m_downLabel;
    QLabel *m_byClassLabel;
    QLabel *m_confLabel;
    QLabel *m_lineLabel;
    QListWidget *m_vehicleList;

    void setupUi();
};

#endif // STATSPANEL_H
