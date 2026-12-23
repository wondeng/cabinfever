#pragma once
#include <cstdint>
#include <optional>

enum class State : uint8_t { Off, Preconditioning, Heating, Cooling, Holding, Fault };
enum class Fault : uint8_t { None, SensorLost, SensorMismatch, CommandLost };

struct Inputs {
    bool power = false;
    bool precondition = false;
    bool clearFault = false;
    float setpointC = 21.0f;
    int fanLevel = 3;                    // 1 to 5
    std::optional<float> frontC;         // empty means the sensor is not answering
    std::optional<float> rearC;
    float secondsSinceCommand = 0.0f;    // age of the last good command frame
    float dt = 0.05f;                    // seconds since the previous step
};

struct Outputs {
    State state = State::Off;
    Fault fault = Fault::None;
    float heater = 0.0f;                 // all three run from 0 to 1
    float cooler = 0.0f;
    float fan = 0.0f;
};

const char* name(State s);
const char* name(Fault f);
