#include "ReceiverConfig.h"
#include "ReceiverController.h"

#include <QCommandLineParser>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickImageProvider>
#include <QColor>
#include <QMutex>
#include <QMutexLocker>

class CameraProvider final : public QQuickImageProvider {
public:
    CameraProvider()
        : QQuickImageProvider(QQuickImageProvider::Image) {}
    void setImage(const QImage &image) {
        QMutexLocker lock(&mutex_);
        image_ = image;
    }
    QImage requestImage(const QString &, QSize *size, const QSize &) override {
        QMutexLocker lock(&mutex_);
        const QImage image = image_;
        if (size) *size = image.isNull() ? QSize(640, 480) : image.size();
        if (!image.isNull())
            return image;
        QImage waiting(640, 480, QImage::Format_RGB32);
        waiting.fill(QColor(QStringLiteral("#0b1118")));
        return waiting;
    }
private:
    QMutex mutex_;
    QImage image_;
};

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("Camera Stream"));
    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addOption({QStringLiteral("config"), QStringLiteral("Receiver JSON configuration"),
                      QStringLiteral("path"), QStringLiteral("config/camera.json")});
    parser.process(app);

    ReceiverConfig config;
    QString error;
    if (!ReceiverConfig::load(parser.value(QStringLiteral("config")), config, error)) {
        qCritical().noquote() << error;
        return 2;
    }
    ReceiverController controller(config);
    if (!controller.start(error))
        qWarning().noquote() << error;
    QQmlApplicationEngine engine;
    auto *cameraProvider = new CameraProvider;
    engine.addImageProvider(QStringLiteral("camera"), cameraProvider);
    QObject::connect(&controller, &ReceiverController::cameraImageChanged,
                     &app, [&controller, cameraProvider] { cameraProvider->setImage(controller.cameraImage()); });
    QObject::connect(&controller, &ReceiverController::cameraSenderIpChanged,
                     &app, [&controller] { qInfo() << "Camera stream sender IP:" << controller.cameraSenderIp(); });
    engine.rootContext()->setContextProperty(QStringLiteral("receiver"), &controller);
    engine.load(QUrl(QStringLiteral("qrc:/main.qml")));
    if (engine.rootObjects().isEmpty())
        return 4;
    qInfo() << "Camera Stream started with config" << parser.value(QStringLiteral("config"));
    return app.exec();
}
