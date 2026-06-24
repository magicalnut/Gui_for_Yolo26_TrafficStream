#include "protocol.h"
#include <QJsonArray>
#include <QJsonDocument>

QJsonObject Protocol::createStartCommand(const QString &folder,float threshold, int line){
    QJsonObject obj;
    obj["cmd"] = QStringLiteral("start");
    obj["folder"] = folder;
    obj["threshold"] = threshold;
    obj["line"] = line;
    return obj;
}

FrameData Protocol::parseFrameData(const QJsonObject &json)
{
    FrameData data;
    data.frameIndex = json["frame"].toInt(-1);

    // 解析 vehicles
    QJsonArray arr = json["vehicles"].toArray();
    for (const auto &v : arr) {
        data.vehicles.append(parseVehicleBox(v.toObject()));
    }

    // 解析检测线
    data.linePosition = json["line"].toDouble(0.5);

    // 解析 stats
    QJsonObject statsObj = json["stats"].toObject();
    data.stats.total = statsObj["total"].toInt(0);
    data.stats.up = statsObj["up"].toInt(0);
    data.stats.down = statsObj["down"].toInt(0);

    QJsonObject byClass = statsObj["byClass"].toObject();
    for (auto it = byClass.begin(); it != byClass.end(); ++it) {
        data.stats.byClass[it.key()] = it.value().toInt(0);
    }

    return data;
}

bool Protocol::isValidFrameData(const QJsonObject &json)
{
    return json.contains("frame") && json.contains("vehicles") && json.contains("stats");
}

VehicleBox Protocol::parseVehicleBox(const QJsonObject &json)
{
    VehicleBox vb;
    vb.trackId = json["trackId"].toInt(-1);
    vb.className = json["class"].toString();
    vb.confidence = static_cast<float>(json["conf"].toDouble(0.0));

    // bbox: [x, y, w, h]
    QJsonArray bboxArr = json["bbox"].toArray();
    if (bboxArr.size() == 4) {
        vb.bbox = QRectF(bboxArr[0].toDouble(), bboxArr[1].toDouble(),
                         bboxArr[2].toDouble(), bboxArr[3].toDouble());
    }

    // trajectory: [[x1,y1], [x2,y2], ...]
    QJsonArray trajArr = json["trajectory"].toArray();
    for (const auto &pt : trajArr) {
        QJsonArray ptArr = pt.toArray();
        if (ptArr.size() == 2) {
            vb.trajectory.append(QPointF(ptArr[0].toDouble(), ptArr[1].toDouble()));
        }
    }

    return vb;
}
