#pragma once
#include <array>
#include <cstddef>
#include "climate_types.h"

struct CanFrame { uint32_t id = 0; std::array<uint8_t, 8> data{}; };

namespace protocol {
constexpr uint32_t kCommandId = 0x310, kStatusId = 0x320, kOutputsId = 0x321;
constexpr uint32_t kLabId = 0x7F0;      // test only: breaks things on purpose

struct Command { Inputs in; uint8_t counter = 0; };
struct Status {
    State state = State::Off; Fault fault = Fault::None;
    std::optional<float> frontC, rearC; uint8_t counter = 0;
};
struct OutputsMsg {
    float heater = 0, cooler = 0, fan = 0, coilC = 0;
    uint8_t commandCounter = 0, counter = 0;
};
struct Lab {
    bool frontUnplugged = false, rearUnplugged = false, busCut = false;
    float rearDriftC = 0, outsideC = 5, sunW = 0; uint8_t counter = 0;
};

uint8_t crc8(const uint8_t* p, size_t n);   // SAE J1850, common in cars
CanFrame encode(const Command&);
CanFrame encode(const Status&);
CanFrame encode(const OutputsMsg&);
CanFrame encode(const Lab&);
// Each returns false if the id or checksum is wrong, or a value is impossible.
bool decode(const CanFrame&, Command&);
bool decode(const CanFrame&, Status&);
bool decode(const CanFrame&, OutputsMsg&);
bool decode(const CanFrame&, Lab&);
}
