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

void StatsPanel::clear()
{
    m_totalLabel->setText(QStringLiteral("0"));
    m_upLabel->setText(QStringLiteral("0"));
    m_downLabel->setText(QStringLiteral("0"));
    m_byClassLabel->setText(QStringLiteral("--"));
}
