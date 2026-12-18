#include "MotorUdpLink.h"

#include <QHostAddress>

MotorUdpLink::MotorUdpLink(const ReceiverConfig &config, QObject *parent)
    : QObject(parent), config_(config)
{
}

void MotorUdpLink::setTargetIp(const QString &sensorIp)
{
    if (targetIp_ == sensorIp) return;
    targetIp_ = sensorIp;
    setStatus(QStringLiteral("CameraTelemetrySensor target: %1:%2")
                  .arg(targetIp_).arg(config_.motorCommandPort));
}

bool MotorUdpLink::sendCommand(int direction)
{
    QHostAddress sensor;
    if (!sensor.setAddress(targetIp_) || sensor.protocol() != QAbstractSocket::IPv4Protocol ||
        sensor.isNull() || sensor.isMulticast() || sensor == QHostAddress::Broadcast ||
        sensor == QHostAddress::AnyIPv4) {
        setStatus(QStringLiteral("Enter a valid CameraTelemetrySensor IPv4 address"));
        return false;
    }

    QString command;
    switch (direction) {
    case 1: command = QStringLiteral("L,500"); break;
    case 2: command = QStringLiteral("R,500"); break;
    case 0: command = QStringLiteral("0,0"); break;
    default:
        setStatus(QStringLiteral("Invalid motor command"));
        return false;
    }

    const QByteArray datagram = command.toLatin1();
    if (commandSocket_.writeDatagram(datagram, sensor, config_.motorCommandPort) != datagram.size()) {
        setStatus(QStringLiteral("Send failed: %1").arg(commandSocket_.errorString()));
        return false;
    }

    lastCommand_ = command;
    setStatus(QStringLiteral("Sent %1 to %2:%3")
                  .arg(command, sensor.toString()).arg(config_.motorCommandPort));
    return true;
}

void MotorUdpLink::setStatus(const QString &status)
{
    if (status_ == status) return;
    status_ = status;
    emit statusChanged(status_);
}
