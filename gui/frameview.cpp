#include "frameview.h"
#include <QPainter>
#include <QPen>
#include <QFont>
#include <QtMath>

FrameView::FrameView(QWidget *parent) : QWidget(parent)
{
    setMinimumSize(640, 360);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

void FrameView::showImage(const QString &imagePath)
{
    m_background = QImage(imagePath);
    if (m_background.isNull()) return;
    m_overlays.clear();
    update();
}

void FrameView::showFrame(const QString &imagePath, const QVector<VehicleBox> &vehicles)
{
    m_background = QImage(imagePath);
    m_overlays = vehicles;
    update();
}

void FrameView::setVirtualLine(double normalizedY)
{
    m_virtualLineY = qBound(0.0, normalizedY, 1.0);
    update();
}

void FrameView::clear()
{
    m_background = QImage();
    m_overlays.clear();
    update();
}

void FrameView::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    // 背景图缩放至 Widget 尺寸
    if (!m_background.isNull()) {
        QImage scaled = m_background.scaled(size(), Qt::KeepAspectRatio, Qt::FastTransformation);
        int x = (width() - scaled.width()) / 2;
        int y = (height() - scaled.height()) / 2;
        painter.drawImage(x, y, scaled);

        // 记录缩放信息用于叠加绘制
        painter.save();
        painter.translate(x, y);
        painter.scale(static_cast<double>(scaled.width()) / m_background.width(),
                      static_cast<double>(scaled.height()) / m_background.height());
    }

    // 绘制叠加层
    drawOverlays(painter);
    drawVirtualLine(painter);

    if (!m_background.isNull()) {
        painter.restore();
    }
}

void FrameView::drawOverlays(QPainter &painter)
{
    for (const auto &vb : m_overlays) {
        drawVehicle(painter, vb);
    }
}

void FrameView::drawVehicle(QPainter &painter, const VehicleBox &vb)
{
    int imgW = m_background.isNull() ? width() : m_background.width();
    int imgH = m_background.isNull() ? height() : m_background.height();

    QRectF box(vb.bbox.x() * imgW, vb.bbox.y() * imgH,
               vb.bbox.width() * imgW, vb.bbox.height() * imgH);

    QColor color = colorForClass(vb.className);
    QPen pen(color, 2);
    painter.setPen(pen);
    painter.setBrush(Qt::NoBrush);
    painter.drawRect(box);

    // 标签：trackID + 车型 + 置信度
    QFont font(QStringLiteral("Arial"), 10);
    painter.setFont(font);
    QString label = QStringLiteral("ID:%1 %2 %3%")
                    .arg(vb.trackId)
                    .arg(vb.className)
                    .arg(static_cast<int>(vb.confidence * 100));
    QRectF textRect(box.left(), box.top() - 18, box.width(), 18);
    painter.fillRect(textRect, color);
    pen.setColor(Qt::white);
    painter.setPen(pen);
    painter.drawText(textRect, Qt::AlignCenter, label);

}

void FrameView::drawVirtualLine(QPainter &painter)
{
    int imgH = m_background.isNull() ? height() : m_background.height();
    int imgW = m_background.isNull() ? width() : m_background.width();

    double y = m_virtualLineY * imgH;
    QPen pen(QColor(0, 255, 255, 180), 2, Qt::DashLine);
    painter.setPen(pen);
    painter.drawLine(QPointF(0, y), QPointF(imgW, y));

    // 标签
    QFont font(QStringLiteral("Arial"), 9);
    painter.setFont(font);
    painter.setPen(Qt::cyan);
    painter.drawText(QPointF(5, y - 5), QStringLiteral("检测线"));
}

QColor FrameView::colorForClass(const QString &className)
{
    if (className == QStringLiteral("car"))       return QColor(0, 255, 0);      // 绿色
    if (className == QStringLiteral("bus"))        return QColor(0, 128, 255);    // 蓝色
    if (className == QStringLiteral("truck"))      return QColor(255, 165, 0);    // 橙色
    if (className == QStringLiteral("motorcycle")) return QColor(255, 0, 255);    // 紫色
    return QColor(255, 255, 0);  // 默认黄色
}
