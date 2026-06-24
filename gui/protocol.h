#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <QString>
#include <QVector>
#include <QMap>
#include <QRectF>
#include <QPointF>
#include <QJsonObject>

// 单辆车检测信息
struct VehicleBox {
    int trackId = -1;
    QString className;// 车型类别
    float confidence = 0.0f;// 检测置信度 [0.0, 1.0]
    QRectF bbox;                     // 归一化坐标 [0,1]
    QVector<QPointF> trajectory;     // 轨迹点序列，归一化坐标 [0,1]
};

// 车流量统计数据
struct TrafficStats {
    int total = 0;
    int up = 0;// 上行方向车流量（越过检测线向上）
    int down = 0;// 下行方向车流量（越过检测线向下）
    QMap<QString, int> byClass;// 按车型分组的数量
};

// 一帧完整数据
struct FrameData {
    int frameIndex = -1;
    QVector<VehicleBox> vehicles;// 当前帧检测到的所有车辆
    TrafficStats stats;// 截至当前帧的累计统计数据
    double linePosition = 0.5;   // 检测线位置，归一化 [0,1]

    bool isValid() const { return frameIndex >= 0; }// 判断是否为有效帧（未解析成功时 index=-1）
};

class Protocol{
public:
    // 创建启动命令 JSON
    static QJsonObject createStartCommand(const QString &folder,float threshold, int line);
    // 从 JSON 解析一帧数据
    static FrameData parseFrameData(const QJsonObject &json);
    // 检查 JSON 是否为合法帧数据
    static bool isValidFrameData(const QJsonObject &json);
private:
    static VehicleBox parseVehicleBox(const QJsonObject &json);
};

#endif // PROTOCOL_H
