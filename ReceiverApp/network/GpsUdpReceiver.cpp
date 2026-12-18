#include "GpsUdpReceiver.h"

#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>
#include <cmath>
#include <limits>

GpsUdpReceiver::GpsUdpReceiver(const ReceiverConfig &config, QObject *parent)
    : QObject(parent), config_(config)
{
    connect(&socket_, &QUdpSocket::readyRead, this, &GpsUdpReceiver::readPendingDatagrams);
    connect(&staleTimer_, &QTimer::timeout, this, &GpsUdpReceiver::refreshStaleStatus);
    staleTimer_.start(250);
}

bool GpsUdpReceiver::start(QString &error)
{
    if (socket_.state() == QAbstractSocket::BoundState)
        return true;
    if (!socket_.bind(QHostAddress(config_.bindAddress), config_.gpsPort)) {
        error = QStringLiteral("GPS UDP bind %1:%2 failed: %3")
                    .arg(config_.bindAddress).arg(config_.gpsPort).arg(socket_.errorString());
        return false;
    }
    emit statusChanged(QStringLiteral("Listening on %1:%2 · waiting for telemetry")
                           .arg(config_.bindAddress).arg(config_.gpsPort));
    return true;
}

bool GpsUdpReceiver::decode(const QByteArray &bytes, GpsTelemetry &telemetry, QString &error) const
{
    if (bytes.isEmpty() || bytes.size() > 4096) {
        error = QStringLiteral("datagram size outside allowed range");
        return false;
    }
    QJsonParseError parseError;
    const auto doc = QJsonDocument::fromJson(bytes, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        error = QStringLiteral("invalid JSON object");
        return false;
    }
    const auto object = doc.object();
    if (object.value("type").toString() != QStringLiteral("gps_telemetry") ||
        !object.value("version").isDouble() || object.value("version").toInt(-1) != 1) {
        error = QStringLiteral("unsupported GPS message type or version");
        return false;
    }
    const auto lat = object.value("latitude");
    const auto lon = object.value("longitude");
    const auto alt = object.value("altitude_m");
    const auto fix = object.value("fix_quality");
    const auto sats = object.value("satellite_count");
    const auto timestamp = object.value("timestamp_ms");
    const auto sequence = object.value("sequence");
    const QString source = object.value("data_source").toString();
    if (!lat.isDouble() || !lon.isDouble() || !alt.isDouble() || !fix.isDouble() ||
        !sats.isDouble() || !timestamp.isDouble() || !sequence.isDouble() ||
        (source != QStringLiteral("gps_sensor") && source != QStringLiteral("gps_simulated"))) {
        error = QStringLiteral("missing or invalid GPS fields");
        return false;
    }
    telemetry.latitude = lat.toDouble();
    telemetry.longitude = lon.toDouble();
    telemetry.altitudeM = alt.toDouble();
    telemetry.fixQuality = fix.toInt(-1);
    telemetry.satelliteCount = sats.toInt(-1);
    telemetry.timestampMs = timestamp.toVariant().toLongLong();
    telemetry.sequence = sequence.toVariant().toLongLong();
    telemetry.source = source;
    if (!std::isfinite(telemetry.latitude) || !std::isfinite(telemetry.longitude) ||
        !std::isfinite(telemetry.altitudeM) || telemetry.latitude < -90 || telemetry.latitude > 90 ||
        telemetry.longitude < -180 || telemetry.longitude > 180 || telemetry.altitudeM < -12000 ||
        telemetry.altitudeM > 100000 || telemetry.fixQuality < 0 || telemetry.fixQuality > 8 ||
        telemetry.satelliteCount < 0 || telemetry.satelliteCount > 99 ||
        telemetry.timestampMs <= 0 || telemetry.sequence < 0 ||
        std::floor(fix.toDouble()) != fix.toDouble() ||
        std::floor(sats.toDouble()) != sats.toDouble() ||
        std::floor(timestamp.toDouble()) != timestamp.toDouble() ||
        std::floor(sequence.toDouble()) != sequence.toDouble() ||
        object.value("version").toDouble() != 1.0) {
        error = QStringLiteral("GPS field value outside permitted range");
        return false;
    }
    if (telemetry.fixQuality > 0 && telemetry.satelliteCount == 0) {
        error = QStringLiteral("a valid fix must report at least one satellite");
        return false;
    }
    return true;
}

void GpsUdpReceiver::readPendingDatagrams()
{
    while (socket_.hasPendingDatagrams()) {
        const qint64 size = socket_.pendingDatagramSize();
        if (size <= 0 || size > 4096) {
            QByteArray discard(1, Qt::Uninitialized);
            socket_.readDatagram(discard.data(), discard.size());
            ++invalidCount_;
            continue;
        }
        QByteArray bytes(qsizetype(size), Qt::Uninitialized);
        if (socket_.readDatagram(bytes.data(), bytes.size()) != size) {
            ++invalidCount_;
            continue;
        }
        GpsTelemetry telemetry;
        QString reason;
        if (!decode(bytes, telemetry, reason) || telemetry.sequence <= lastSequence_) {
            ++invalidCount_;
            emit invalidDatagram(reason.isEmpty() ? QStringLiteral("replayed or out-of-order sequence") : reason);
            continue;
        }
        latest_ = telemetry;
        lastSequence_ = telemetry.sequence;
        lastReceivedAtMs_ = QDateTime::currentMSecsSinceEpoch();
        emit telemetryReceived(latest_);
        refreshStaleStatus();
    }
}

void GpsUdpReceiver::refreshStaleStatus()
{
    if (lastReceivedAtMs_ < 0) {
        emit statusChanged(QStringLiteral("NO DATA · rejected %1 datagrams").arg(invalidCount_));
        return;
    }
    const qint64 age = QDateTime::currentMSecsSinceEpoch() - lastReceivedAtMs_;
    const QString state = age <= config_.gpsStaleMs ? QStringLiteral("CONNECTED") : QStringLiteral("STALE");
    emit statusChanged(QStringLiteral("%1 · %2 · %3 ms ago · rejected %4 datagrams")
                           .arg(state, latest_.source).arg(age).arg(invalidCount_));
}
