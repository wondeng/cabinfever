#include "check.h"
#include <cmath>
#include <cstdio>
#include "bus.h"
#include "scenario.h"
#include "virtual_car.h"
using namespace protocol;

namespace {
// Exercise the same encoded CAN frames and car endpoint used by the live UI.
// Observe decoded telemetry rather than reaching into the controller.
struct WireRig {
    std::pair<std::unique_ptr<Bus>, std::unique_ptr<Bus>> bus = openPair();
    VirtualCar car{*bus.second};
    Status status;
    OutputsMsg outputs;

    void tick(std::optional<CanFrame> command = std::nullopt) {
        if (command) bus.first->send(*command);
        CHECK(car.tick());
        CanFrame frame;
        bool gotStatus = false, gotOutputs = false;
        while (bus.first->receive(frame)) {
            if (decode(frame, status)) gotStatus = true;
            else if (decode(frame, outputs)) gotOutputs = true;
        }
        CHECK(gotStatus && gotOutputs);
    }
};

Command heating(uint8_t counter) {
    Command c;
    c.in.power = true;
    c.counter = counter;
    return c;
}
void stopped(const WireRig& w) {
    CHECK(w.status.state == State::Fault);
    CHECK(w.status.fault == Fault::CommandLost);
    CHECK(w.outputs.heater == 0 && w.outputs.cooler == 0);
}
}

int main() {
    test("checksum matches the published SAE J1850 value", [] {
        CHECK(crc8(reinterpret_cast<const uint8_t*>("123456789"), 9) == 0x4B);
    });
    test("a command survives the trip", [] {
        Command a, b; a.in.power = true; a.in.setpointC = 22.5f; a.in.fanLevel = 5; a.counter = 77;
        CHECK(decode(encode(a), b));
        CHECK(b.in.power && !b.in.precondition && b.in.setpointC == 22.5f && b.in.fanLevel == 5 && b.counter == 77);
    });
    test("an unplugged sensor and a negative reading survive the trip", [] {
        Status a, b; a.rearC = -12.34f;
        CHECK(decode(encode(a), b));
        CHECK(!b.frontC && b.rearC && std::fabs(*b.rearC + 12.34f) < 0.01f);
    });
    test("flipping any single bit is always caught", [] {
        const CanFrame f = encode(Command{});
        for (int i = 0; i < 64; ++i) { CanFrame g = f; g.data[i / 8] ^= uint8_t(1 << i % 8); Command c; CHECK(!decode(g, c)); }
    });
    test("frames cross the local bus", [] {
        auto a = openLocalBus(47011, 47012), b = openLocalBus(47012, 47011);
        a->send(encode(Command{})); CanFrame f; Command c;
        bool got = false; for (int i = 0; i < 100000 && !got; ++i) got = b->receive(f);
        CHECK(got && decode(f, c)); CHECK(!b->receive(f));
    });
    test("a frozen command cannot keep the heater alive", [] {
        WireRig w;
        const CanFrame frozen = encode(heating(0));
        w.tick(frozen);
        CHECK(w.status.state == State::Heating && w.outputs.heater > 0);
        for (int i = 0; i < 45; ++i) w.tick(frozen);
        stopped(w);
        // A healthy sender returning does not implicitly clear a latched fault.
        w.tick(encode(heating(1)));
        stopped(w);
        Command clear = heating(2);
        clear.in.clearFault = true;
        w.tick(encode(clear));
        CHECK(w.status.state == State::Off && w.outputs.heater == 0);
        w.tick(encode(heating(3)));
        CHECK(w.status.state == State::Heating && w.outputs.heater > 0);
    });
    test("delayed and repeated commands cannot fake forward progress", [] {
        WireRig w;
        w.tick(encode(heating(40)));
        w.tick(encode(heating(41)));
        CHECK(w.status.state == State::Heating);
        for (int i = 0; i < 45; ++i)
            w.tick(encode(heating(uint8_t(40 + i % 2))));
        stopped(w);
        CHECK(w.outputs.commandCounter == 41);
    });
    test("fresh counters survive rollover and skipped frames", [] {
        WireRig w;
        for (int counter : {253, 254, 255, 0, 2, 3}) {
            w.tick(encode(heating(uint8_t(counter))));
            CHECK(w.status.state == State::Heating && w.outputs.heater > 0);
            CHECK(w.outputs.commandCounter == counter);
        }
        for (int i = 4; i < 65; ++i) {
            w.tick(encode(heating(uint8_t(i))));
            CHECK(w.status.fault == Fault::None);
        }
    });
    test("corrupt frames and silence cannot postpone the command timeout", [] {
        WireRig w;
        w.tick(encode(heating(10)));
        CHECK(w.status.state == State::Heating);
        for (int i = 0; i < 45; ++i) {
            CanFrame bad = encode(heating(uint8_t(11 + i)));
            bad.data[0] ^= 1;  // Leave the checksum unchanged.
            if (i % 2) w.tick(bad);
            else w.tick();
        }
        stopped(w);
        CHECK(w.outputs.commandCounter == 10);
    });

    test("with nothing running, the cabin drifts to the outside temperature", [] {
        CabinModel m; m.reset(25); m.outsideC = 5;
        for (int i = 0; i < 20000; ++i) m.step(0, 0, 0, 0.05f);
        CHECK(std::fabs(m.cabinC - 5) < 0.1f);
    });
    test("the same seed gives the same drive, and files keep it intact", [] {
        const Scenario s = randomDrive(7); save(s, "roundtrip.drive");
        const Scenario t = load("roundtrip.drive"); std::remove("roundtrip.drive");
        CHECK(s.events.size() == t.events.size() && s.outsideC == t.outsideC);
        for (size_t i = 0; i < s.events.size() && i < t.events.size(); ++i)
            CHECK(std::fabs(s.events[i].at - t.events[i].at) < 1e-3f && s.events[i].act == t.events[i].act && s.events[i].value == t.events[i].value);
    });
    return finish();
}
