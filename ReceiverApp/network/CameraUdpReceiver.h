#pragma once

#include "../ReceiverConfig.h"
#include "protocol/JpegFrameReassembler.h"

#include <QImage>
#include <QObject>
#include <QTimer>
#include <QUdpSocket>

class CameraUdpReceiver : public QObject {
    Q_OBJECT
public:
    explicit CameraUdpReceiver(const ReceiverConfig &config, QObject *parent = nullptr);
    bool start(QString &error);
    void stop();
    void setPaused(bool paused);
    quint16 localPort() const { return socket_.localPort(); }

signals:
    void frameReceived(const QImage &image, quint32 frameId, quint16 packetCount,
                       const QHostAddress &senderAddress);
    void statusChanged(const QString &status);
    void errorOccurred(const QString &error);

private slots:
    void readPendingDatagrams();
    void refreshStatus();
    void discardPendingDatagrams();

private:
    ReceiverConfig config_;
    QUdpSocket socket_;
    QTimer statusTimer_;
    Protocol::JpegFrameReassembler reassembler_;
    qint64 lastFrameAtMs_ = -1;
    quint64 invalidPackets_ = 0;
    quint32 lastFrameId_ = 0;
    quint16 lastChunkCount_ = 0;
    bool paused_ = false;
};
