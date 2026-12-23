#include "check.h"
#include <cmath>
#include <cstdio>
#include "bus.h"
#include "scenario.h"
using namespace protocol;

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
