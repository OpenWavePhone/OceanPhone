#include "CallHistory.h"
#include "DialNumber.h"
#include "HalfRadio.h"
#include "Links.h"
#include "Telephony.h"

#include <OpenWave/Application.h>
#include <OpenWave/ApplicationChannel.h>
#include <OpenWave/WallpaperClient.h>
#include <QGuiApplication>
#include <QIcon>
#include <QJsonObject>
#include <QQmlApplicationEngine>
#include <QTimer>

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("Phone"));
    app.setApplicationVersion(QStringLiteral("0.1.0"));
    app.setOrganizationName(QStringLiteral("OpenWave"));
    app.setOrganizationDomain(QStringLiteral("openwave.org"));
    app.setDesktopFileName(QStringLiteral("com.openwave.phone"));
    app.setWindowIcon(QIcon(QStringLiteral(":/qt/qml/OceanPhone/assets/icon.svg")));

    DialNumber dialNumber;
    HalfRadio radio;
    Telephony telephony(&radio);
    CallHistory callHistory(&radio);
    Links links;
    WallpaperClient wallpaper;
    QQmlApplicationEngine engine;
    OpenWave::Application::initialize(&engine);
    engine.setInitialProperties({{QStringLiteral("dialNumber"), QVariant::fromValue(&dialNumber)},
                                 {QStringLiteral("telephony"), QVariant::fromValue(&telephony)},
                                 {QStringLiteral("callHistory"), QVariant::fromValue(&callHistory)},
                                 {QStringLiteral("links"), QVariant::fromValue(&links)},
                                 {QStringLiteral("wallpaperClient"), QVariant::fromValue(&wallpaper)}});
    ApplicationChannel lifecycle(OpenWaveApplications::instanceAddress(QCoreApplication::applicationPid()),
        [&app, &dialNumber](const QJsonObject &message) {
            const QString command = message.value(QStringLiteral("command")).toString();
            if (command == QStringLiteral("activate")) {
                dialNumber.open(message.value(QStringLiteral("arguments")).toVariant().toStringList());
                return QString();
            }
            if (command != QStringLiteral("quit"))
                return QStringLiteral("Unsupported Phone request.");
            QTimer::singleShot(50, &app, &QCoreApplication::quit);
            return QString();
        });
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app,
                     [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.loadFromModule("OceanPhone", "Main");
    dialNumber.open(app.arguments().mid(1));
    return app.exec();
}
