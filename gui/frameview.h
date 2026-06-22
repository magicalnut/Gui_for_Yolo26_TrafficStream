#ifndef FRAMEVIEW_H
#define FRAMEVIEW_H

#include <QWidget>
#include <QImage>
#include "protocol.h"

class FrameView : public QWidget
{
    Q_OBJECT
public:
    explicit FrameView(QWidget *parent = 0);

    // 显示纯图片（观图模式）
    void showImage(const QString &imagePath);
    // 显示图片 + 检测叠加（检测模式）
    void showFrame(const QString &imagePath, const QVector<VehicleBox> &vehicles);
    // 设置虚拟检测线 y 坐标（归一化值，0.0~1.0，映射到像素）
    void setVirtualLine(double normalizedY);
    // 清空画面
    void clear();

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QImage m_background;
    QVector<VehicleBox> m_overlays;
    double m_virtualLineY = 0.5;  // 归一化 [0,1]，默认居中

    static QColor colorForClass(const QString &className);
    void drawOverlays(QPainter &painter);
    void drawVehicle(QPainter &painter, const VehicleBox &vb);
    void drawVirtualLine(QPainter &painter);
signals:

public slots:
};

#endif // FRAMEVIEW_H
