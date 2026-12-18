
#include "protocol/JpegPacketizer.h"
#include "protocol/GpsNmea.h"

#include <QCoreApplication>
#include <QCommandLineParser>
#include <QTimer>
#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>
#include <QFile>
#include <QUdpSocket>
#include <QSerialPort>
#include <QHostAddress>

#include <opencv2/opencv.hpp>

#include <iostream>
#include <vector>
#include <cstdint>

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    QCommandLineParser parser;
    parser.addHelpOption();

    // Read configuration file path.
    QString configPath = "config/sensorservice.json";

    for (int i = 1; i + 1 < argc; ++i) {
        if (QString::fromLocal8Bit(argv[i]) == "--config") {
            configPath = QString::fromLocal8Bit(argv[i + 1]);
        }
    }

    // Load JSON configuration.
    QJsonObject configObject;
    QFile configFile(configPath);

    if (configFile.open(QIODevice::ReadOnly)) {
        QJsonDocument document =
            QJsonDocument::fromJson(configFile.readAll());

        if (document.isObject()) {
            configObject = document.object();
        }
    } else {
        std::cerr << "Cannot open configuration file: "
                  << configPath.toStdString() << '\n';
        return 1;
    }

    auto getConfig = [&](const char *key, const char *fallback) {
        auto value = configObject.value(QLatin1String(key));

        return value.isUndefined()
            ? QString::fromLatin1(fallback)
            : value.toVariant().toString();
    };

    // Correct option definition: name, description, default value.
    auto addOption = [&](QString name,
                         QString description,
                         QString defaultValue) {
        parser.addOption({
            name,
            description,
            name,
            defaultValue
        });
    };

    parser.addOption({
        "config",
        "JSON configuration file",
        "path",
        configPath
    });

    addOption("camera", "Camera device index or path",
              getConfig("camera_device", "0"));

    addOption("receiver", "Receiver IPv4 address",
              getConfig("receiver_ip", "127.0.0.1"));

    addOption("camera-port", "Camera UDP port",
              getConfig("camera_port", "5004"));

    addOption("gps-port", "GPS UDP port",
              getConfig("gps_port", "5005"));

    addOption("width", "Camera capture width",
              getConfig("width", "640"));

    addOption("height", "Camera capture height",
              getConfig("height", "480"));

    addOption("fps", "Camera frames per second",
              getConfig("fps", "30"));

    addOption("gps-device", "GPS UART device",
              getConfig("gps_serial_port", ""));

    addOption("gps-baud", "GPS UART baud rate",
              getConfig("gps_baud", "9600"));

    addOption("gps-simulated", "Enable simulated GPS",
              getConfig("gps_simulated", "false"));

    parser.process(app);

    // Network configuration.
    QUdpSocket udp;

    QHostAddress receiverAddress(parser.value("receiver"));

    if (receiverAddress.isNull()) {
        std::cerr << "Invalid receiver IP address\n";
        return 1;
    }

    const quint16 cameraPort =
        parser.value("camera-port").toUShort();

    const quint16 gpsPort =
        parser.value("gps-port").toUShort();

    // Camera configuration.
    QString cameraDevice = parser.value("camera");

    bool isCameraIndex = false;
    int cameraIndex = cameraDevice.toInt(&isCameraIndex);

    int width = parser.value("width").toInt();
    int height = parser.value("height").toInt();
    int fps = parser.value("fps").toInt();

    if (width <= 0 || height <= 0) {
        std::cerr << "Invalid camera resolution\n";
        return 1;
    }

    if (fps <= 0) {
        fps = 30;
    }

    cv::VideoCapture camera;

    bool cameraOpened = isCameraIndex
    ? camera.open(cameraIndex, cv::CAP_V4L2)
    : camera.open(cameraDevice.toStdString(), cv::CAP_V4L2);
    if (cameraOpened) {
        camera.set(cv::CAP_PROP_FRAME_WIDTH, width);
        camera.set(cv::CAP_PROP_FRAME_HEIGHT, height);
        camera.set(cv::CAP_PROP_FPS, fps);

        std::cout << "Camera opened: "
                  << cameraDevice.toStdString() << '\n';
    } else {
        std::cerr << "Camera unavailable: "
                  << cameraDevice.toStdString() << '\n';
    }

    // GPS UART configuration.
    QSerialPort serial;
    QByteArray serialBuffer;

    Protocol::GpsFix latestGps;
    bool haveGps = false;

    const bool simulatedGps =
        parser.value("gps-simulated").compare(
            "true", Qt::CaseInsensitive) == 0;

    QString gpsDevice = parser.value("gps-device");

    if (!gpsDevice.isEmpty()) {
        serial.setPortName(gpsDevice);
        serial.setBaudRate(parser.value("gps-baud").toInt());

        if (serial.open(QIODevice::ReadOnly)) {
            std::cout << "GPS UART opened: "
                      << gpsDevice.toStdString() << '\n';

            QObject::connect(
                &serial,
                &QSerialPort::readyRead,
                &app,
                [&]() {
                    serialBuffer += serial.readAll();

                    while (serialBuffer.contains('\n')) {
                        int end = serialBuffer.indexOf('\n');

                        QByteArray line =
                            serialBuffer.left(end).trimmed();

                        serialBuffer.remove(0, end + 1);

                        Protocol::GpsFix fix;

                        if (Protocol::parseNmea(
                                line.toStdString(), fix)
                            && fix.valid) {
                            latestGps = fix;
                            haveGps = true;
                        }
                    }
                });

        } else {
            std::cerr << "GPS UART unavailable: "
                      << serial.errorString().toStdString()
                      << '\n';
        }
    }

    // Camera transmission timer.
    QTimer cameraTimer;

    cameraTimer.setInterval(qMax(1, 1000 / fps));

    uint32_t frameId = 0;

    QObject::connect(
        &cameraTimer,
        &QTimer::timeout,
        &app,
        [&]() {
            if (!cameraOpened) {
                return;
            }

            cv::Mat frame;

            if (!camera.read(frame) || frame.empty()) {
                std::cerr << "Camera frame read failed\n";
                return;
            }

            std::vector<uchar> jpeg;

            if (!cv::imencode(
                    ".jpg",
                    frame,
                    jpeg,
                    {cv::IMWRITE_JPEG_QUALITY, 80})) {
                return;
            }

            Protocol::UdpPacketList packets;

            if (!Protocol::packetizeJpegFrame(
                    jpeg,
                    ++frameId,
                    static_cast<uint32_t>(
                        QDateTime::currentMSecsSinceEpoch()),
                    packets)) {
                return;
            }

            for (const auto &packet : packets) {
                if (udp.writeDatagram(
                        reinterpret_cast<const char *>(packet.data()),
                        qsizetype(packet.size()),
                        receiverAddress,
                        cameraPort) < 0) {
                    std::cerr << "Camera UDP send failed: "
                              << udp.errorString().toStdString()
                              << '\n';
                }
            }
        });

    cameraTimer.start();

    // GPS transmission timer.
    QTimer gpsTimer;
    gpsTimer.setInterval(1000);

    QObject::connect(
        &gpsTimer,
        &QTimer::timeout,
        &app,
        [&]() {
            Protocol::GpsFix fix = latestGps;
            QString source = "gps_sensor";

            if (simulatedGps) {
                fix = {17.0, 78.0, 500.0, 1, 8, true};
                source = "gps_simulated";
            } else if (!haveGps) {
                return;
            }

            QJsonObject gpsData {
                {"type", "gps_telemetry"},
                {"version", 1},
                {"latitude", fix.latitude},
                {"longitude", fix.longitude},
                {"altitude_m", fix.altitudeM},
                {"fix_quality", fix.fixQuality},
                {"satellite_count", fix.satellites},
                {"timestamp_ms",
                 QDateTime::currentMSecsSinceEpoch()},
                {"sequence",
                 QDateTime::currentSecsSinceEpoch()},
                {"data_source", source}
            };

            QByteArray datagram =
                QJsonDocument(gpsData).toJson(
                    QJsonDocument::Compact);

            if (udp.writeDatagram(
                    datagram,
                    receiverAddress,
                    gpsPort) < 0) {
                std::cerr << "GPS UDP send failed: "
                          << udp.errorString().toStdString()
                          << '\n';
            }
        });

    gpsTimer.start();

    std::cout << "SensorService running\n";
    std::cout << "Receiver: "
              << receiverAddress.toString().toStdString()
              << '\n';
    std::cout << "Camera UDP port: " << cameraPort << '\n';
    std::cout << "GPS UDP port: " << gpsPort << '\n';
    std::cout << "Simulated GPS: "
              << (simulatedGps ? "enabled" : "disabled")
              << '\n';

    return app.exec();
}
