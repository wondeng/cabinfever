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
    const auto command = protocol::encode(c);
    const auto lab = protocol::encode(protocol::Lab{frontUnplugged_, rearUnplugged_, busCut_,
                                              rearDrifting_ ? 9.0f : 0.0f, float(outside_), 0, counter_});
    for (const auto& frame : {command, lab}) {
        bus_->send(frame);
        record(frame, true, true);
    }
    emit changed();   // also refreshes "stale" when nothing is arriving
}

void ClimateClient::listen() {
    CanFrame f;
    bool news = false;
    while (bus_->receive(f)) {
        protocol::Status s;
        protocol::OutputsMsg o;
        const bool statusOk = protocol::decode(f, s);
        const bool outputsOk = protocol::decode(f, o);
        record(f, false, statusOk || outputsOk);
        if (statusOk) {
            // A frozen sender can repeat one frame forever. Only a moving
            // counter proves the other side is alive.
            if (!everHeard() || s.counter != status_.counter) sinceStatus_.start();
            status_ = s;
            news = true;
        } else if (outputsOk) {
            if (!sinceOutputs_.isValid() || o.counter != outputs_.counter) sinceOutputs_.start();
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

void ClimateClient::record(const CanFrame& frame, bool tx, bool valid) {
    if (tx) ++txCount_;
    else {
        ++rxCount_;
        if (!valid) ++invalidCount_;
    }
    trace_.push_back({clock_.elapsed(), frame, tx, valid, ++sequence_});
    if (trace_.size() > 256) trace_.pop_front();
}

QVariantList ClimateClient::traceSnapshot() const {
    QVariantList result;
    result.reserve(qsizetype(trace_.size()));
    for (auto it = trace_.rbegin(); it != trace_.rend(); ++it) {
        const auto& entry = *it;
        QString bytes;
        for (auto byte : entry.frame.data) {
            if (!bytes.isEmpty()) bytes += QLatin1Char(' ');
            bytes += QStringLiteral("%1").arg(unsigned(byte), 2, 16, QLatin1Char('0')).toUpper();
        }
        QString type;
        switch (entry.frame.id) {
        case protocol::kCommandId: type = QStringLiteral("Command"); break;
        case protocol::kStatusId: type = QStringLiteral("Status"); break;
        case protocol::kOutputsId: type = QStringLiteral("Outputs"); break;
        case protocol::kLabId: type = QStringLiteral("Lab"); break;
        default: type = QStringLiteral("Other"); break;
        }
        result.push_back(QVariantMap{
            {QStringLiteral("seq"), double(entry.sequence)},
            {QStringLiteral("time"), entry.ms / 1000.0},
            {QStringLiteral("direction"), entry.tx ? QStringLiteral("TX") : QStringLiteral("RX")},
            {QStringLiteral("id"), QStringLiteral("0x") + QString::number(entry.frame.id, 16).toUpper()},
            {QStringLiteral("type"), type},
            {QStringLiteral("bytes"), bytes},
            {QStringLiteral("counter"), int(entry.frame.data[6])},
            {QStringLiteral("valid"), entry.valid}
        });
    }
    return result;
}

QVariantMap ClimateClient::traceStats() const {
    return {{QStringLiteral("tx"), double(txCount_)},
            {QStringLiteral("rx"), double(rxCount_)},
            {QStringLiteral("ignored"), double(invalidCount_)}};
}
