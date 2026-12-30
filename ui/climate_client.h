#pragma once
#include <QElapsedTimer>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QVariant>
#include <memory>
#include <deque>
#include "bus.h"

// Everything the screen knows about the car arrives here as CAN frames.
class ClimateClient : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool power MEMBER power_ NOTIFY changed)
    Q_PROPERTY(bool precondition MEMBER precondition_ NOTIFY changed)
    Q_PROPERTY(double setpoint READ setpoint WRITE setSetpoint NOTIFY changed)
    Q_PROPERTY(int fanLevel MEMBER fanLevel_ NOTIFY changed)

    Q_PROPERTY(bool everHeard READ everHeard NOTIFY changed)
    Q_PROPERTY(bool stale READ stale NOTIFY changed)
    Q_PROPERTY(double age READ age NOTIFY changed)
    Q_PROPERTY(QString state READ state NOTIFY changed)
    Q_PROPERTY(QString fault READ fault NOTIFY changed)
    Q_PROPERTY(QVariant front READ front NOTIFY changed)
    Q_PROPERTY(QVariant rear READ rear NOTIFY changed)
    Q_PROPERTY(double heater READ heater NOTIFY changed)
    Q_PROPERTY(double cooler READ cooler NOTIFY changed)
    Q_PROPERTY(double fan READ fan NOTIFY changed)
    Q_PROPERTY(double roundTripMs READ roundTripMs NOTIFY changed)
    Q_PROPERTY(bool outputsLive READ outputsLive NOTIFY changed)
    Q_PROPERTY(double coil READ coil NOTIFY changed)
    Q_PROPERTY(double elapsedSeconds READ elapsedSeconds NOTIFY changed)

    Q_PROPERTY(QString crashResult READ crashResult NOTIFY changed)

    // The lab: faults you cause on purpose.
    Q_PROPERTY(bool frontUnplugged MEMBER frontUnplugged_ NOTIFY changed)
    Q_PROPERTY(bool rearUnplugged MEMBER rearUnplugged_ NOTIFY changed)
    Q_PROPERTY(bool rearDrifting MEMBER rearDrifting_ NOTIFY changed)
    Q_PROPERTY(bool busCut MEMBER busCut_ NOTIFY changed)
    Q_PROPERTY(double outside MEMBER outside_ NOTIFY changed)
public:
    static constexpr int kStaleMs = 500;    // ten missed frames in a row

    ClimateClient(std::unique_ptr<Bus> bus, QObject* parent = nullptr);
    Q_INVOKABLE void clearFault() { clearFrames_ = 3; }
    Q_INVOKABLE void runCrashTest();    // 1,000 new random drives each press

    double setpoint() const { return setpoint_; }
    void setSetpoint(double c);
    bool everHeard() const { return sinceStatus_.isValid(); }
    bool stale() const { return !everHeard() || sinceStatus_.elapsed() > kStaleMs; }
    double age() const { return everHeard() ? sinceStatus_.elapsed() / 1000.0 : 0; }
    QString state() const { return name(status_.state); }
    QString fault() const { return name(status_.fault); }
    QVariant front() const { return status_.frontC ? QVariant(double(*status_.frontC)) : QVariant(); }
    QVariant rear() const { return status_.rearC ? QVariant(double(*status_.rearC)) : QVariant(); }
    double heater() const { return outputs_.heater; }
    double cooler() const { return outputs_.cooler; }
    double fan() const { return outputs_.fan; }
    bool outputsLive() const { return !stale() && sinceOutputs_.isValid() && sinceOutputs_.elapsed() <= kStaleMs; }
    double coil() const { return outputs_.coilC; }
    double elapsedSeconds() const { return clock_.elapsed() / 1000.0; }
    // Bounded screen-endpoint trace; TX denotes a send attempt, not wire delivery.
    Q_INVOKABLE QVariantList traceSnapshot() const;
    Q_INVOKABLE QVariantMap traceStats() const;
    double roundTripMs() const { return roundTripMs_; }
    QString crashResult() const { return crashResult_; }
signals:
    void changed();
private:
    void listen();
    void talk();
    void record(const CanFrame& frame, bool tx, bool valid);
    struct TraceEntry {
        qint64 ms;
        CanFrame frame;
        bool tx, valid;
        quint64 sequence;
    };
    std::deque<TraceEntry> trace_;
    quint64 txCount_ = 0, rxCount_ = 0, invalidCount_ = 0, sequence_ = 0;
    std::unique_ptr<Bus> bus_;
    QTimer listenTimer_, talkTimer_;
    QElapsedTimer sinceStatus_, sinceOutputs_, clock_;
    qint64 sentAt_[256] = {};
    protocol::Status status_;
    protocol::OutputsMsg outputs_;
    uint8_t counter_ = 0, lastEcho_ = 0;
    int clearFrames_ = 0;
    QString crashResult_;
    uint32_t nextSeed_ = 0;
    double roundTripMs_ = 0;
    bool power_ = false, precondition_ = false;
    double setpoint_ = 21;
    int fanLevel_ = 3;
    bool frontUnplugged_ = false, rearUnplugged_ = false, rearDrifting_ = false, busCut_ = false;
    double outside_ = 5;
};
