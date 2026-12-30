#include <QElapsedTimer>
#include <QFont>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QTimer>
#include <cstdio>
#include <tuple>
#include "climate_client.h"
#include "virtual_car.h"

// Normally the car is a separate program, climate_node. With --demo, and always
// in a browser, the car runs in here too. Both ways use the same CAN frames.
static int runApp(int argc, char** argv) try {
    QGuiApplication app(argc, argv);
    for (const char* f : {":/fonts/Inter-Light.otf", ":/fonts/Inter-Regular.otf", ":/fonts/Inter-Medium.otf"})
        QFontDatabase::addApplicationFont(QString::fromLatin1(f));
    app.setFont(QFont(QStringLiteral("Inter")));

    const QStringList args = app.arguments();
    const bool smokeTest = args.contains(QStringLiteral("--smoke-test"));
    const int at = int(args.indexOf(QStringLiteral("--can")));
    const std::string can = at > 0 && at + 1 < args.size() ? args[at + 1].toStdString() : std::string();
#ifdef __EMSCRIPTEN__
    const bool demo = true;
#else
    const bool demo = smokeTest || args.contains(QStringLiteral("--demo"));
#endif

    std::unique_ptr<Bus> screenEnd, carEnd;
    std::unique_ptr<VirtualCar> car;
    QTimer carTimer;
    QElapsedTimer carClock;
    qint64 carSteps = 0;
    if (demo) {
        std::tie(screenEnd, carEnd) = openPair();
        car = std::make_unique<VirtualCar>(*carEnd);
        carTimer.setTimerType(Qt::PreciseTimer);
        // If drawing falls behind, take extra steps so the car keeps real time.
        // Capped, so a tab that slept for an hour does not replay the hour.
        carClock.start();
        QObject::connect(&carTimer, &QTimer::timeout, [&car, &carClock, &carSteps] {
            const qint64 due = carClock.elapsed() / 50;
            if (due - carSteps > 20) carSteps = due - 1;
            for (; carSteps < due; ++carSteps) car->tick();
        });
        carTimer.start(25);
    } else {
        screenEnd = openBus(can, true);
    }

    ClimateClient climate(std::move(screenEnd));
    bool qmlError = false;
    QQmlApplicationEngine engine;
    if (smokeTest) {
        QObject::connect(&engine, &QQmlEngine::warnings, &app, [&](const QList<QQmlError>& warnings) {
            for (const auto& warning : warnings) {
                const QString message = warning.description();
                if (message.contains(QStringLiteral("TypeError")) ||
                    message.contains(QStringLiteral("ReferenceError")) ||
                    message.contains(QStringLiteral("Cannot assign"))) qmlError = true;
            }
        });
    }
    engine.rootContext()->setContextProperty(QStringLiteral("climate"), &climate);
    if (smokeTest || args.contains(QStringLiteral("--engineer")))
        engine.setInitialProperties({{QStringLiteral("engineering"), true}});
    engine.load(QUrl(QStringLiteral("qrc:/CabinFever/Main.qml")));
    if (engine.rootObjects().isEmpty()) return 1;
    if (smokeTest) {
        // Exercise the real Qt screen, in-memory CAN link, and controller.
        // Fail if telemetry or the sensor fault response is missing.
        climate.setProperty("power", true);
        QTimer::singleShot(1500, &app, [&] {
            const auto trace = climate.traceSnapshot();
            const auto stats = climate.traceStats();
            if (!climate.outputsLive() || climate.heater() <= 0 || trace.isEmpty()
                    || stats.value(QStringLiteral("tx")).toDouble() <= 0
                    || stats.value(QStringLiteral("rx")).toDouble() <= 0) {
                std::fprintf(stderr, "Engineer smoke test: live telemetry missing\n");
                app.exit(1);
                return;
            }
            climate.setProperty("frontUnplugged", true);
        });
        QTimer::singleShot(3000, &app, [&] {
            if (qmlError || !climate.outputsLive() || climate.fault() != QStringLiteral("SensorLost")
                    || climate.heater() != 0 || climate.front().isValid()) {
                std::fprintf(stderr, "Engineer smoke test: QML error or sensor fault response missing\n");
                app.exit(1);
                return;
            }
            std::puts("Engineer smoke test: telemetry and sensor fault passed");
            app.exit(0);
        });
    }
    return app.exec();
} catch (const std::exception& e) {
    std::fprintf(stderr, "Could not start: %s\n", e.what());
    return 1;
}

#ifdef __EMSCRIPTEN__
// Some Emscripten versions silently drop a main() that takes arguments.
int main() {
    static char name[] = "cabin_screen";
    static char* argv[] = {name, nullptr};
    return runApp(1, argv);
}
#else
int main(int argc, char** argv) { return runApp(argc, argv); }
#endif
