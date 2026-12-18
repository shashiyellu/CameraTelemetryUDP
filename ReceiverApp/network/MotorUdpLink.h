#pragma once

#include "../ReceiverConfig.h"

#include <QObject>
#include <QUdpSocket>

class MotorUdpLink : public QObject {
    Q_OBJECT
public:
    explicit MotorUdpLink(const ReceiverConfig &config, QObject *parent = nullptr);
    QString status() const { return status_; }
    QString lastCommand() const { return lastCommand_; }
    void setTargetIp(const QString &sensorIp);
    Q_INVOKABLE bool sendCommand(int direction);

signals:
    void statusChanged(const QString &status);

private:
    void setStatus(const QString &status);
    ReceiverConfig config_;
    QUdpSocket commandSocket_;
    QString targetIp_;
    QString status_ = QStringLiteral("Waiting for the camera sender to identify the command target");
    QString lastCommand_ = QStringLiteral("No command sent");
};
