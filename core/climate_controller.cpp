#include "climate_controller.h"
#include <algorithm>
#include <cmath>

const char* name(State s) {
    switch (s) {
        case State::Off: return "Off";
        case State::Preconditioning: return "Preconditioning";
        case State::Heating: return "Heating";
        case State::Cooling: return "Cooling";
        case State::Holding: return "Holding";
        case State::Fault: return "Fault";
    }
    return "?";
}
const char* name(Fault f) {
    switch (f) {
        case Fault::None: return "None";
        case Fault::SensorLost: return "SensorLost";
        case Fault::SensorMismatch: return "SensorMismatch";
        case Fault::CommandLost: return "CommandLost";
    }
    return "?";
}

namespace {
// Only call this once both readings are known to be usable.
float errorC(const Inputs& in) { return in.setpointC - (*in.frontC + *in.rearC) / 2; }
}

// The order matters: look for danger, pick a state, then act on it. A fault
// found in this step cuts the heat in this step.
Outputs ClimateController::step(const Inputs& in) {
    const Fault now = checkFaults(in);
    state_ = nextState(in, now);
    if (state_ != State::Fault) fault_ = Fault::None;
    else if (fault_ == Fault::None) fault_ = now;   // remember the first cause

    if (state_ == State::Heating) mode_ = Mode::Heat;
    else if (state_ == State::Cooling) mode_ = Mode::Cool;
    else if (state_ == State::Preconditioning) mode_ = chooseMode(errorC(in), mode_);
    else mode_ = Mode::Rest;

    Outputs out = drive(in);
    out.state = state_;
    out.fault = fault_;
    return out;
}

// Written so that NaN fails: every comparison with NaN is false.
bool ClimateController::usable(const std::optional<float>& r) {
    return r && *r >= kMinValidC && *r <= kMaxValidC;
}

Fault ClimateController::checkFaults(const Inputs& in) {
    // A missing sensor is certain, so act at once.
    if (!usable(in.frontC) || !usable(in.rearC)) {
        mismatchFor_ = 0;
        return Fault::SensorLost;
    }
    // Two sensors can disagree briefly for innocent reasons, such as warm air
    // reaching the front first. Only a lasting disagreement is a fault.
    const bool apart = std::fabs(*in.frontC - *in.rearC) > kMismatchC;
    mismatchFor_ = apart ? mismatchFor_ + in.dt : 0;
    if (mismatchFor_ >= kMismatchSeconds) return Fault::SensorMismatch;

    // If the car is off there is nothing to shut down, so silence is fine.
    if (state_ != State::Off && in.secondsSinceCommand > kCommandTimeout) return Fault::CommandLost;
    return Fault::None;
}

// Hysteresis: start when the error passes the band, but keep going until the
// target itself. One shared threshold would flick the heater on and off.
ClimateController::Mode ClimateController::chooseMode(float error, Mode current) {
    if (current == Mode::Heat && error > 0) return Mode::Heat;
    if (current == Mode::Cool && error < 0) return Mode::Cool;
    if (error > kBandC) return Mode::Heat;
    if (error < -kBandC) return Mode::Cool;
    return Mode::Rest;
}

State ClimateController::nextState(const Inputs& in, Fault now) const {
    if (now != Fault::None) return State::Fault;
    // Latched: the cause being gone is not enough, the driver must agree.
    if (state_ == State::Fault) return in.clearFault ? State::Off : State::Fault;
    if (!in.power) return in.precondition ? State::Preconditioning : State::Off;

    switch (chooseMode(errorC(in), mode_)) {
        case Mode::Heat: return State::Heating;
        case Mode::Cool: return State::Cooling;
        case Mode::Rest: break;
    }
    return State::Holding;
}

// Proportional plus integral control. The proportional part shrinks as we get
// close, so in tough weather it settles short of the target, where its push only
// equals the heat leaking out. The integral part learns that missing push.
Outputs ClimateController::drive(const Inputs& in) {
    Outputs out;
    if (state_ == State::Off || state_ == State::Fault) {
        learned_ = 0;
        learnedFor_ = Mode::Rest;
        return out;
    }
    out.fan = float(in.fanLevel) / 5.0f;
    // Keep what we learned while resting. Forgetting it here made the cabin
    // sag before each new heating cycle. The crash tester found that.
    if (mode_ == Mode::Rest) return out;
    if (mode_ != learnedFor_) {
        learned_ = 0;
        learnedFor_ = mode_;
    }

    const float distance = mode_ == Mode::Heat ? errorC(in) : -errorC(in);
    const float push = kP * distance + learned_;
    // Anti windup: stop learning while already at full power, or the stored
    // push would carry the cabin far past the target.
    if (push < 1.0f) learned_ += (kI * distance + kCreep) * in.dt;

    (mode_ == Mode::Heat ? out.heater : out.cooler) = std::clamp(push, 0.0f, 1.0f);
    return out;
}
