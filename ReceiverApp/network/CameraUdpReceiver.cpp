#include "CameraUdpReceiver.h"

#include <QDateTime>
#include <QBuffer>
#include <QImageReader>

CameraUdpReceiver::CameraUdpReceiver(const ReceiverConfig &config, QObject *parent)
    : QObject(parent), config_(config), reassembler_(std::chrono::milliseconds(config.cameraTimeoutMs))
{
    connect(&socket_, &QUdpSocket::readyRead, this, &CameraUdpReceiver::readPendingDatagrams);
    connect(&statusTimer_, &QTimer::timeout, this, &CameraUdpReceiver::refreshStatus);
    statusTimer_.start(500);
}

bool CameraUdpReceiver::start(QString &error)
{
    if (socket_.state() == QAbstractSocket::BoundState)
        return true;
    QHostAddress address(config_.bindAddress);
    if (!socket_.bind(address, config_.cameraPort)) {
        error = QStringLiteral("Camera UDP bind %1:%2 failed: %3")
                    .arg(config_.bindAddress).arg(config_.cameraPort).arg(socket_.errorString());
        return false;
    }
    emit statusChanged(QStringLiteral("Listening on %1:%2")
                           .arg(config_.bindAddress).arg(config_.cameraPort));
    return true;
}

void CameraUdpReceiver::stop()
{
    socket_.close();
    paused_ = false;
    reassembler_ = Protocol::JpegFrameReassembler(std::chrono::milliseconds(config_.cameraTimeoutMs));
    lastFrameAtMs_ = -1;
    emit statusChanged(QStringLiteral("Stopped"));
}

void CameraUdpReceiver::setPaused(bool paused)
{
    if (paused_ == paused)
        return;
    if (!paused)
        discardPendingDatagrams();
    paused_ = paused;
    if (paused_) {
        reassembler_ = Protocol::JpegFrameReassembler(std::chrono::milliseconds(config_.cameraTimeoutMs));
        discardPendingDatagrams();
    } else {
        // Frames received during pause are intentionally discarded. Start the
        // resumed stream with a clean reassembly state as well.
        reassembler_ = Protocol::JpegFrameReassembler(std::chrono::milliseconds(config_.cameraTimeoutMs));
    }
    refreshStatus();
}

void CameraUdpReceiver::discardPendingDatagrams()
{
    while (socket_.hasPendingDatagrams()) {
        const qint64 size = socket_.pendingDatagramSize();
        if (size < 0) break;
        QByteArray datagram;
        datagram.resize(qsizetype(size));
        socket_.readDatagram(datagram.data(), datagram.size());
    }
}

void CameraUdpReceiver::readPendingDatagrams()
{
    if (paused_) {
        discardPendingDatagrams();
        return;
    }
    char buffer[Protocol::MAX_UDP_PACKET_SIZE];
    while (socket_.hasPendingDatagrams()) {
        const qint64 pendingSize = socket_.pendingDatagramSize();
        QHostAddress sender;
        quint16 senderPort = 0;
        const qint64 readSize = socket_.readDatagram(buffer, sizeof(buffer), &sender, &senderPort);
        if (pendingSize < 0 || pendingSize > sizeof(buffer) || readSize != pendingSize) {
            ++invalidPackets_;
            continue;
        }
        Protocol::CameraPacketHeader header{};
        if (!Protocol::decodeCameraHeader(reinterpret_cast<const uint8_t *>(buffer),
                                          size_t(readSize), header)) {
            ++invalidPackets_;
            continue;
        }
        auto frame = reassembler_.accept(reinterpret_cast<const uint8_t *>(buffer), size_t(readSize));
        if (!frame)
            continue;
        QByteArray jpeg(reinterpret_cast<const char *>(frame->data()), qsizetype(frame->size()));
        QBuffer input(&jpeg);
        input.open(QIODevice::ReadOnly);
        QImageReader reader(&input, "JPEG");
        const QSize dimensions = reader.size();
        if (!dimensions.isValid() || dimensions.width() > 4096 || dimensions.height() > 4096 ||
            qint64(dimensions.width()) * dimensions.height() > 16'000'000) {
            ++invalidPackets_;
            emit errorOccurred(QStringLiteral("Rejected JPEG frame with invalid or excessive dimensions"));
            continue;
        }
        const QImage image = reader.read();
        if (image.isNull()) {
            ++invalidPackets_;
            emit errorOccurred(QStringLiteral("A complete camera frame was not valid JPEG data"));
            continue;
        }
        lastFrameAtMs_ = QDateTime::currentMSecsSinceEpoch();
        lastFrameId_ = header.frameId;
        lastChunkCount_ = header.totalChunks;
        emit frameReceived(image, lastFrameId_, lastChunkCount_, sender);
        refreshStatus();
    }
}

void CameraUdpReceiver::refreshStatus()
{
    if (paused_) {
        emit statusChanged(QStringLiteral("Paused · waiting for resume"));
        return;
    }
    if (socket_.state() != QAbstractSocket::BoundState) {
        emit statusChanged(QStringLiteral("Stopped"));
        return;
    }
    reassembler_.cleanup();
    if (lastFrameAtMs_ < 0) {
        emit statusChanged(QStringLiteral("Listening · waiting for valid frames · rejected %1 packets")
                               .arg(invalidPackets_));
        return;
    }
    const qint64 age = QDateTime::currentMSecsSinceEpoch() - lastFrameAtMs_;
    const QString state = age <= config_.cameraTimeoutMs ? QStringLiteral("LIVE") : QStringLiteral("STALE");
    emit statusChanged(QStringLiteral("%1 · frame %2 · %3 chunks · %4 ms ago · rejected %5")
                           .arg(state).arg(lastFrameId_).arg(lastChunkCount_).arg(age).arg(invalidPackets_));
}
