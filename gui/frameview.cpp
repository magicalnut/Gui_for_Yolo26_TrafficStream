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
    showImage(QImage(imagePath));
}

void FrameView::showImage(const QImage &image)
{
    m_background = image;
    m_overlays.clear();
    update();
}

void FrameView::showFrame(const QString &imagePath, const QVector<VehicleBox> &vehicles,
                           double linePosition)
{
    showFrame(QImage(imagePath), vehicles, linePosition);
}

void FrameView::showFrame(const QImage &image, const QVector<VehicleBox> &vehicles,
                           double linePosition)
{
    m_background = image;
    m_overlays = vehicles;
    m_virtualLineY = qBound(0.0, linePosition, 1.0);
    update();
}

void FrameView::setVirtualLine(double normalizedY)
{
    m_virtualLineY = qBound(0.0, normalizedY, 1.0);
    update();
}

void FrameView::setHighlightTrackId(int trackId)
{
    m_highlightTrackId = trackId;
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

    QColor color = colorForClass(vb.className);
    bool highlight = (vb.trackId == m_highlightTrackId);

    // 绘制轨迹线（要先画，在边界框下层）
    if (vb.trajectory.size() > 1) {
        for (int i = 1; i < vb.trajectory.size(); ++i) {
            double alpha = static_cast<double>(i) / vb.trajectory.size();
            QColor trailColor(color.red() * alpha, color.green() * alpha,
                              color.blue() * alpha);
            QPen trailPen(trailColor, 2);
            painter.setPen(trailPen);
            QPointF p0(vb.trajectory[i - 1].x() * imgW,
                       vb.trajectory[i - 1].y() * imgH);
            QPointF p1(vb.trajectory[i].x() * imgW,
                       vb.trajectory[i].y() * imgH);
            painter.drawLine(p0, p1);
        }
    }

    // 绘制边界框
    QRectF box(vb.bbox.x() * imgW, vb.bbox.y() * imgH,
               vb.bbox.width() * imgW, vb.bbox.height() * imgH);

    QPen pen(highlight ? QColor(255, 60, 60) : color, highlight ? 3 : 2);
    if (highlight) {
        // 高亮外发光（红色）
        QPen glow(QColor(255, 0, 0, 120), 5);
        painter.setPen(glow);
        painter.setBrush(Qt::NoBrush);
        painter.drawRect(box);
    }
    painter.setPen(pen);
    painter.setBrush(Qt::NoBrush);
    painter.drawRect(box);

    // 标签：trackID + 车型 + 置信度
    QFont font(QStringLiteral("Arial"), highlight ? 12 : 10, highlight ? QFont::Bold : QFont::Normal);
    painter.setFont(font);
    QString label = QStringLiteral("ID:%1 %2 %3%")
                    .arg(vb.trackId)
                    .arg(vb.className)
                    .arg(static_cast<int>(vb.confidence * 100));
    QRectF textRect(box.left(), box.top() - (highlight ? 20 : 18), box.width(), highlight ? 20 : 18);
    painter.fillRect(textRect, highlight ? QColor(255, 0, 0) : color);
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
    if (className == QStringLiteral("car")) return QColor(0, 255, 0);      // 绿色
    if (className == QStringLiteral("bus")) return QColor(0, 128, 255);    // 蓝色
    if (className == QStringLiteral("van")) return QColor(255, 255, 0);    // 黄色
    return QColor(0, 255, 255);  // 默认青色
}
