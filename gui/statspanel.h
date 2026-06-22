#ifndef STATSPANEL_H
#define STATSPANEL_H

#include <QWidget>
#include <QLabel>
#include <QVBoxLayout>
#include <QGroupBox>
#include "protocol.h"

class StatsPanel : public QWidget
{
    Q_OBJECT
public:
    explicit StatsPanel(QWidget *parent = 0);

signals:

public slots:
    void updateStats(const TrafficStats &stats);
    void clear();

private:
    QLabel *m_totalLabel;
    QLabel *m_upLabel;
    QLabel *m_downLabel;
    QLabel *m_byClassLabel;

    void setupUi();
};

#endif // STATSPANEL_H
