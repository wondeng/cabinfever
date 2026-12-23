#include "climate_client.h"
#include <algorithm>
#include "crash_test.h"

ClimateClient::ClimateClient(std::unique_ptr<Bus> bus, QObject* parent) : QObject(parent), bus_(std::move(bus)) {
    clock_.start();
    connect(&listenTimer_, &QTimer::timeout, this, &ClimateClient::listen);
    connect(&talkTimer_, &QTimer::timeout, this, &ClimateClient::talk);
    listenTimer_.setTimerType(Qt::PreciseTimer);
    listenTimer_.start(10);
    talkTimer_.start(50);
}

void ClimateClient::setSetpoint(double c) {
    setpoint_ = std::clamp(c, 16.0, 28.0);
    emit changed();
}

void ClimateClient::talk() {
    protocol::Command c;
    c.in.power = power_;
    c.in.precondition = precondition_;
    c.in.clearFault = clearFrames_ > 0;
    c.in.setpointC = float(setpoint_);
    c.in.fanLevel = fanLevel_;
    c.counter = ++counter_;
    if (clearFrames_ > 0) --clearFrames_;
    sentAt_[counter_] = clock_.nsecsElapsed();
    bus_->send(protocol::encode(c));
    bus_->send(protocol::encode(protocol::Lab{frontUnplugged_, rearUnplugged_, busCut_,
                                              rearDrifting_ ? 9.0f : 0.0f, float(outside_), 0, counter_}));
    emit changed();   // also refreshes "stale" when nothing is arriving
}

void ClimateClient::listen() {
    CanFrame f;
    bool news = false;
    while (bus_->receive(f)) {
        protocol::Status s;
        protocol::OutputsMsg o;
        if (protocol::decode(f, s)) {
            // A frozen sender can repeat one frame forever. Only a moving
            // counter proves the other side is alive.
            if (!everHeard() || s.counter != status_.counter) sinceStatus_.start();
            status_ = s;
            news = true;
        } else if (protocol::decode(f, o)) {
            if (o.commandCounter != lastEcho_) {
                lastEcho_ = o.commandCounter;
                const double ms = double(clock_.nsecsElapsed() - sentAt_[lastEcho_]) / 1e6;
                roundTripMs_ = roundTripMs_ == 0 ? ms : roundTripMs_ * 0.9 + ms * 0.1;
            }
            outputs_ = o;
            news = true;
        }
    }
    if (news) emit changed();
}

void ClimateClient::runCrashTest() {
    constexpr uint32_t kDrives = 1000;
    const auto crash = crashTest(nextSeed_, kDrives);
    if (crash) crashResult_ = QStringLiteral("Drive %1 broke a rule: %2").arg(crash->seed).arg(QString::fromStdString(crash->rule));
    else crashResult_ = QStringLiteral("Drives %L1 to %L2: no rule broken").arg(nextSeed_ + 1).arg(nextSeed_ + kDrives);
    nextSeed_ += kDrives;
    emit changed();
}
