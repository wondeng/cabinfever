#include "protocol.h"
#include <algorithm>
#include <cmath>

// Every frame: bytes 0 to 5 payload, byte 6 rolling counter, byte 7 checksum.
namespace protocol {
uint8_t crc8(const uint8_t* p, size_t n) {
    uint8_t c = 0xFF;
    while (n--) {
        c ^= *p++;
        for (int i = 0; i < 8; ++i) c = (c & 0x80) ? uint8_t((c << 1) ^ 0x1D) : uint8_t(c << 1);
    }
    return c ^ 0xFF;
}
namespace {
constexpr int16_t kNoReading = 0x7FFF;

// The id is part of the checksum, so a frame can never pass as another type.
uint8_t checksum(const CanFrame& f) {
    uint8_t b[9] = {uint8_t(f.id >> 8), uint8_t(f.id)};
    std::copy_n(f.data.begin(), 7, b + 2);
    return crc8(b, 9);
}
CanFrame seal(CanFrame f, uint8_t counter) {
    f.data[6] = counter;
    f.data[7] = checksum(f);
    return f;
}
bool good(const CanFrame& f, uint32_t id) { return f.id == id && f.data[7] == checksum(f); }

void putTemp(CanFrame& f, int at, std::optional<float> c) {
    const int16_t v = c ? int16_t(std::lround(std::clamp(*c, -300.f, 300.f) * 100)) : kNoReading;
    f.data[at] = uint8_t(uint16_t(v) >> 8);
    f.data[at + 1] = uint8_t(v);
}
std::optional<float> getTemp(const CanFrame& f, int at) {
    const int16_t v = int16_t(uint16_t(f.data[at] << 8 | f.data[at + 1]));
    if (v == kNoReading) return std::nullopt;
    return v / 100.0f;
}
uint8_t pct(float x) { return uint8_t(std::lround(std::clamp(x, 0.f, 1.f) * 200)); }
}

CanFrame encode(const Command& m) {
    CanFrame f{kCommandId, {}};
    f.data[0] = uint8_t(m.in.power | m.in.precondition << 1 | m.in.clearFault << 2);
    f.data[1] = uint8_t(std::lround(m.in.setpointC * 2));
    f.data[2] = uint8_t(m.in.fanLevel);
    return seal(f, m.counter);
}
bool decode(const CanFrame& f, Command& m) {
    if (!good(f, kCommandId)) return false;
    const float set = f.data[1] / 2.0f;
    const int fan = f.data[2];
    if (set < 15 || set > 30 || fan < 1 || fan > 5) return false;
    m.in.power = f.data[0] & 1;
    m.in.precondition = f.data[0] & 2;
    m.in.clearFault = f.data[0] & 4;
    m.in.setpointC = set;
    m.in.fanLevel = fan;
    m.counter = f.data[6];
    return true;
}
CanFrame encode(const Status& m) {
    CanFrame f{kStatusId, {}};
    f.data[0] = uint8_t(m.state);
    f.data[1] = uint8_t(m.fault);
    putTemp(f, 2, m.frontC);
    putTemp(f, 4, m.rearC);
    return seal(f, m.counter);
}
bool decode(const CanFrame& f, Status& m) {
    if (!good(f, kStatusId) || f.data[0] > uint8_t(State::Fault) || f.data[1] > uint8_t(Fault::CommandLost)) return false;
    m = {State(f.data[0]), Fault(f.data[1]), getTemp(f, 2), getTemp(f, 4), f.data[6]};
    return true;
}
CanFrame encode(const OutputsMsg& m) {
    CanFrame f{kOutputsId, {}};
    f.data[0] = pct(m.heater);
    f.data[1] = pct(m.cooler);
    f.data[2] = pct(m.fan);
    putTemp(f, 3, m.coilC);
    f.data[5] = m.commandCounter;
    return seal(f, m.counter);
}
bool decode(const CanFrame& f, OutputsMsg& m) {
    if (!good(f, kOutputsId)) return false;
    m = {f.data[0] / 200.f, f.data[1] / 200.f, f.data[2] / 200.f,
         getTemp(f, 3).value_or(0), f.data[5], f.data[6]};
    return true;
}
CanFrame encode(const Lab& m) {
    CanFrame f{kLabId, {}};
    f.data[0] = uint8_t(m.frontUnplugged | m.rearUnplugged << 1 | m.busCut << 2);
    f.data[1] = uint8_t(int8_t(std::lround(m.rearDriftC)));
    f.data[2] = uint8_t(int8_t(std::lround(m.outsideC)));
    f.data[3] = uint8_t(std::lround(m.sunW));
    return seal(f, m.counter);
}
bool decode(const CanFrame& f, Lab& m) {
    if (!good(f, kLabId)) return false;
    m = {bool(f.data[0] & 1), bool(f.data[0] & 2), bool(f.data[0] & 4),
         float(int8_t(f.data[1])), float(int8_t(f.data[2])), float(f.data[3]), f.data[6]};
    return true;
}
}
