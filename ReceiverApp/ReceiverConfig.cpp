#include "ReceiverConfig.h"

#include <QFile>
#include <QHostAddress>
#include <QJsonDocument>
#include <QJsonObject>

bool ReceiverConfig::load(const QString &path, ReceiverConfig &config, QString &error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        error = QStringLiteral("Cannot read receiver configuration %1: %2")
                    .arg(path, file.errorString());
        return false;
    }
    QJsonParseError parseError;
    const auto document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        error = QStringLiteral("Invalid receiver JSON: %1").arg(parseError.errorString());
        return false;
    }
    const auto object = document.object();
    config.bindAddress = object.value("bind_address").toString(config.bindAddress);
    const int cameraPort = object.value("camera_port").toInt(config.cameraPort);
    const int gpsPort = object.value("gps_port").toInt(config.gpsPort);
    const int motorCommandPort = object.value("motor_command_port").toInt(config.motorCommandPort);
    if (cameraPort < 1 || cameraPort > 65535 || gpsPort < 1 || gpsPort > 65535 ||
        motorCommandPort < 1 || motorCommandPort > 65535) {
        error = QStringLiteral("UDP ports must be in the range 1–65535");
        return false;
    }
    config.cameraPort = quint16(cameraPort);
    config.gpsPort = quint16(gpsPort);
    config.motorCommandPort = quint16(motorCommandPort);
    config.cameraTimeoutMs = object.value("camera_timeout_ms").toInt(config.cameraTimeoutMs);
    config.gpsStaleMs = object.value("gps_stale_ms").toInt(config.gpsStaleMs);

    QHostAddress address;
    if (!address.setAddress(config.bindAddress) || address.protocol() != QAbstractSocket::IPv4Protocol) {
        error = QStringLiteral("bind_address must be a valid IPv4 address");
        return false;
    }
    if (config.cameraTimeoutMs < 100 || config.gpsStaleMs < 100) {
        error = QStringLiteral("Timeout values must be at least 100 ms");
        return false;
    }
    return true;
}
