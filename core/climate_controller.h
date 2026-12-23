#pragma once
#include "climate_types.h"

// Decides what the heater, cooler and fan do, 20 times a second.
//
// No heap, no Qt, no clock, no I/O. Time only enters through Inputs::dt,
// which is why the same code can run live or thousands of times faster.
class ClimateController {
public:
    Outputs step(const Inputs& in);

    static constexpr float kBandC = 0.8f;            // drift allowed before acting
    static constexpr float kMismatchC = 5.0f;
    static constexpr float kMismatchSeconds = 3.0f;
    static constexpr float kCommandTimeout = 2.0f;
    static constexpr float kMinValidC = -60.0f, kMaxValidC = 100.0f;

    // Control gains, found by running the tests and the crash tester.
    static constexpr float kP = 0.25f;               // push per degree of error
    static constexpr float kI = 0.008f;              // extra push per degree second
    static constexpr float kCreep = 0.001f;          // keeps the last bit of error moving

private:
    enum class Mode : int8_t { Cool = -1, Rest = 0, Heat = 1 };

    Fault checkFaults(const Inputs& in);
    State nextState(const Inputs& in, Fault now) const;
    Outputs drive(const Inputs& in);
    static bool usable(const std::optional<float>& reading);
    static Mode chooseMode(float error, Mode current);

    State state_ = State::Off;
    Fault fault_ = Fault::None;
    Mode mode_ = Mode::Rest;          // what we are doing about the temperature
    Mode learnedFor_ = Mode::Rest;    // which direction learned_ belongs to
    float learned_ = 0.0f;            // the integral term
    float mismatchFor_ = 0.0f;        // seconds the sensors have disagreed
};
