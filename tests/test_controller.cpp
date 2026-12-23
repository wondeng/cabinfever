#include "check.h"
#include <algorithm>
#include <cmath>
#include "rig.h"

// What the controller promises, one promise per test.
static Inputs at(float c, float target = 21) {
    Inputs i; i.power = true; i.frontC = i.rearC = c; i.setpointC = target; return i;
}
static Outputs hold(ClimateController& c, const Inputs& i, float seconds) {
    Outputs o; for (float t = 0; t < seconds; t += i.dt) o = c.step(i); return o;
}
int main() {
    std::puts("States and outputs");
    test("stays Off with everything at zero until asked", [] {
        ClimateController c; Inputs i = at(5); i.power = false; const Outputs o = c.step(i);
        CHECK(o.state == State::Off && o.heater == 0 && o.cooler == 0 && o.fan == 0);
    });
    test("heats a cold cabin", [] {
        ClimateController c; const Outputs o = hold(c, at(5), 1);
        CHECK(o.state == State::Heating); CHECK(o.heater > 0 && o.cooler == 0);
    });
    test("cools a hot cabin", [] {
        ClimateController c; const Outputs o = hold(c, at(35), 1);
        CHECK(o.state == State::Cooling); CHECK(o.cooler > 0 && o.heater == 0);
    });
    test("holds when already comfortable", [] {
        ClimateController c; CHECK(hold(c, at(21.2f), 1).state == State::Holding);
    });
    test("keeps heating inside the band until it reaches the target", [] {
        ClimateController c; hold(c, at(18), 1);
        CHECK(hold(c, at(20.5f), 1).state == State::Heating);
        CHECK(hold(c, at(21.1f), 1).state == State::Holding);
        CHECK(hold(c, at(20.5f), 1).state == State::Holding);
        CHECK(hold(c, at(19.8f), 1).state == State::Heating);
    });
    test("fan follows the driver", [] {
        ClimateController c; Inputs i = at(5); i.fanLevel = 5; CHECK(std::fabs(c.step(i).fan - 1.0f) < 0.01f);
        i.fanLevel = 1; CHECK(std::fabs(c.step(i).fan - 0.2f) < 0.01f);
    });
    test("preconditions with nobody in the car, and power takes over", [] {
        ClimateController c; Inputs i = at(5); i.power = false; i.precondition = true;
        const Outputs o = hold(c, i, 1); CHECK(o.state == State::Preconditioning); CHECK(o.heater > 0);
        i.power = true; CHECK(c.step(i).state == State::Heating);
    });
    test("turning it off stops everything at once", [] {
        ClimateController c; Inputs i = at(5); hold(c, i, 1); i.power = false; const Outputs o = c.step(i);
        CHECK(o.state == State::Off && o.heater == 0 && o.fan == 0);
        i.power = true; CHECK(c.step(i).state == State::Heating);
    });

    std::puts("\nFaults");
    test("a lost sensor cuts the heater in the very same step", [] {
        ClimateController c; Inputs i = at(5); hold(c, i, 1); i.frontC.reset(); const Outputs o = c.step(i);
        CHECK(o.state == State::Fault && o.fault == Fault::SensorLost); CHECK(o.heater == 0 && o.cooler == 0);
    });
    test("a nonsense reading counts as a lost sensor", [] {
        for (float bad : {-80.0f, 300.0f, NAN}) { ClimateController c; Inputs i = at(5); hold(c, i, 1); i.rearC = bad; CHECK(c.step(i).fault == Fault::SensorLost); }
    });
    test("a brief disagreement is forgiven, a long one is not", [] {
        ClimateController c; Inputs i = at(15); i.rearC = 23;
        CHECK(hold(c, i, 2).state != State::Fault);
        i.rearC = 15; hold(c, i, 1); i.rearC = 23;
        CHECK(hold(c, i, 2).state != State::Fault);
        CHECK(hold(c, i, 1.5f).fault == Fault::SensorMismatch);
    });
    test("losing the screen stops the heat, but only if it was running", [] {
        ClimateController c; Inputs i = at(5); hold(c, i, 1); i.secondsSinceCommand = 2.5f;
        const Outputs o = c.step(i); CHECK(o.fault == Fault::CommandLost && o.heater == 0);
        ClimateController idle; i.power = false; CHECK(idle.step(i).state == State::Off);
    });
    test("a fault stays until it is fixed AND cleared", [] {
        ClimateController c; Inputs i = at(5); hold(c, i, 1); i.frontC.reset(); CHECK(c.step(i).state == State::Fault);
        i.clearFault = true; CHECK(c.step(i).state == State::Fault);
        i.clearFault = false; i.frontC = 5; CHECK(hold(c, i, 5).state == State::Fault);
        i.clearFault = true; Outputs o = c.step(i); CHECK(o.state == State::Off && o.fault == Fault::None);
        i.clearFault = false; CHECK(c.step(i).state == State::Heating);
    });

    std::puts("\nIn the simulated cabin");
    test("warms 5 C to 21 C within 40 s and overshoots less than 1.5 C", [] {
        Rig r; r.cabin.outsideC = 5; r.cabin.reset(5); Inputs i; i.power = true;
        float reached = -1, peak = -99;
        for (int n = 0; n < 2400; ++n) { r.hear(i); r.step(0.05f); if (reached < 0 && r.cabin.cabinC >= 21) reached = float(r.time); peak = std::max(peak, r.cabin.cabinC); }
        std::printf("      reached target: %.1f s, overshoot: %.2f C\n", double(reached), double(peak - 21));
        CHECK(reached > 0 && reached < 40); CHECK(reached > 0 && peak < 22.5f);
    });
    return finish();
}
