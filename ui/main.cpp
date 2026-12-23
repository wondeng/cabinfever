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
    const int at = int(args.indexOf(QStringLiteral("--can")));
    const std::string can = at > 0 && at + 1 < args.size() ? args[at + 1].toStdString() : std::string();
#ifdef __EMSCRIPTEN__
    const bool demo = true;
#else
    const bool demo = args.contains(QStringLiteral("--demo"));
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
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("climate"), &climate);
    engine.load(QUrl(QStringLiteral("qrc:/CabinFever/Main.qml")));
    return engine.rootObjects().isEmpty() ? 1 : app.exec();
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
