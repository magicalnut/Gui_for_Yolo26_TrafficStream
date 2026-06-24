#include "statspanel.h"
#include <QFont>

StatsPanel::StatsPanel(QWidget *parent) : QWidget(parent)
{
    setupUi();
    clear();

}
void StatsPanel::setupUi()
{
    auto *group = new QGroupBox(QStringLiteral("车流量统计"), this);
    auto *layout = new QVBoxLayout(group);

    QFont valueFont(QStringLiteral("Arial"), 14, QFont::Bold);
    QFont labelFont(QStringLiteral("Arial"), 9);

    auto makeRow = [&](const QString &labelText, QLabel *&valueLabel) {
        auto *row = new QHBoxLayout();
        auto *lbl = new QLabel(labelText);
        lbl->setFont(labelFont);
        valueLabel = new QLabel(QStringLiteral("0"));
        valueLabel->setFont(valueFont);
        valueLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        row->addWidget(lbl);
        row->addStretch();
        row->addWidget(valueLabel);
        layout->addLayout(row);
    };

    makeRow(QStringLiteral("总车流量:"), m_totalLabel);
    makeRow(QStringLiteral("上行:"), m_upLabel);
    makeRow(QStringLiteral("下行:"), m_downLabel);

    layout->addSpacing(8);
    auto *classLbl = new QLabel(QStringLiteral("车型分布:"));
    classLbl->setFont(labelFont);
    layout->addWidget(classLbl);

    m_byClassLabel = new QLabel();
    m_byClassLabel->setFont(QFont(QStringLiteral("Arial"), 10));
    m_byClassLabel->setWordWrap(true);
    layout->addWidget(m_byClassLabel);

    layout->addSpacing(8);

    // 检测参数信息
    auto *paramLbl = new QLabel(QStringLiteral("检测参数:"));
    paramLbl->setFont(labelFont);
    layout->addWidget(paramLbl);

    m_confLabel = new QLabel();
    m_confLabel->setFont(QFont(QStringLiteral("Arial"), 9));
    layout->addWidget(m_confLabel);

    m_lineLabel = new QLabel();
    m_lineLabel->setFont(QFont(QStringLiteral("Arial"), 9));
    layout->addWidget(m_lineLabel);

    layout->addSpacing(8);

    // 当前目标列表
    auto *targetLbl = new QLabel(QStringLiteral("当前目标:"));
    targetLbl->setFont(labelFont);
    layout->addWidget(targetLbl);

    m_vehicleList = new QListWidget();
    m_vehicleList->setFont(QFont(QStringLiteral("Arial"), 8));
    m_vehicleList->setMaximumHeight(260);
    m_vehicleList->setAlternatingRowColors(true);
    layout->addWidget(m_vehicleList);

    connect(m_vehicleList, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
        int trackId = item->data(Qt::UserRole).toInt();
        emit vehicleSelected(trackId);
    });

    layout->addStretch();

    auto *outerLayout = new QVBoxLayout(this);
    outerLayout->setContentsMargins(0, 0, 0, 0);
    outerLayout->addWidget(group);
}

void StatsPanel::updateStats(const TrafficStats &stats)
{
    m_totalLabel->setText(QString::number(stats.total));
    m_upLabel->setText(QString::number(stats.up));
    m_downLabel->setText(QString::number(stats.down));

    QStringList classLines;
    for (auto it = stats.byClass.begin(); it != stats.byClass.end(); ++it) {
        classLines << QStringLiteral("%1: %2").arg(it.key()).arg(it.value());
    }
    m_byClassLabel->setText(classLines.join(QStringLiteral("  |  ")));
}

void StatsPanel::setVehicles(const QVector<VehicleBox> &vehicles)
{
    m_vehicleList->clear();
    for (const auto &v : vehicles) {
        QString text = QStringLiteral("ID:%1 %2 %3%")
                       .arg(v.trackId)
                       .arg(v.className)
                       .arg(static_cast<int>(v.confidence * 100));
        auto *item = new QListWidgetItem(text, m_vehicleList);
        item->setData(Qt::UserRole, v.trackId);
    }
}

void StatsPanel::setParams(float confidence, double linePosition)
{
    m_confLabel->setText(QStringLiteral("置信度: %1").arg(confidence, 0, 'f', 2));
    m_lineLabel->setText(QStringLiteral("检测线: %1%").arg(static_cast<int>(linePosition * 100)));
}

void StatsPanel::clear()
{
    m_totalLabel->setText(QStringLiteral("0"));
    m_upLabel->setText(QStringLiteral("0"));
    m_downLabel->setText(QStringLiteral("0"));
    m_byClassLabel->setText(QStringLiteral("--"));
    m_confLabel->setText(QStringLiteral("置信度: --"));
    m_lineLabel->setText(QStringLiteral("检测线: --"));
    m_vehicleList->clear();
}
