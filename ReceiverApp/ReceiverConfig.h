#pragma once

#include <QString>

struct ReceiverConfig {
    QString bindAddress = "0.0.0.0";
    quint16 cameraPort = 5004;
    quint16 gpsPort = 5005;
    quint16 motorCommandPort = 5006;
    int cameraTimeoutMs = 2000;
    int gpsStaleMs = 5000;

    static bool load(const QString &path, ReceiverConfig &config, QString &error);
};
