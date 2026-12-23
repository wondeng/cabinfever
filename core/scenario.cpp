#include "scenario.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <random>
#include <sstream>
#include <stdexcept>

namespace {
const char* const kActs[] = {"power", "precondition", "setpoint", "fan", "clear", "front_unplug",
                             "rear_unplug", "rear_drift", "bus_cut", "outside", "sun"};
}

Scenario randomDrive(uint32_t seed) {
    std::mt19937 rng(seed);
    // Written out by hand because standard distributions differ between
    // compilers, and a seed should mean the same drive on every computer.
    auto between = [&](float lo, float hi) { return lo + (hi - lo) * float(rng() / 4294967296.0); };
    auto whole = [&](int lo, int hi) { return lo + int(rng() % uint32_t(hi - lo + 1)); };

    Scenario s;
    s.outsideC = std::round(between(-20, 42));
    s.sunW = std::round(between(0, 15));
    s.startC = s.outsideC;
    s.events.push_back({0.5f, Act::Setpoint, float(whole(32, 56)) / 2});
    s.events.push_back({0.5f, Act::Fan, float(whole(1, 5))});
    s.events.push_back({1.0f, whole(0, 3) ? Act::Power : Act::Precondition, 1});
    if (seed % 3 == 0) return s;     // a third of drives are calm, to test comfort

    for (int i = whole(1, 6); i > 0; --i) {
        const float t = std::round(between(2, 100) * 20) / 20, back = t + float(whole(1, 100)) / 10;
        switch (whole(0, 8)) {
            case 0: s.events.push_back({t, Act::FrontUnplug, 1}); s.events.push_back({back, Act::FrontUnplug, 0}); break;
            case 1: s.events.push_back({t, Act::RearUnplug, 1}); s.events.push_back({back, Act::RearUnplug, 0}); break;
            case 2: s.events.push_back({t, Act::RearDrift, float(whole(-12, 12))}); s.events.push_back({back, Act::RearDrift, 0}); break;
            case 3: s.events.push_back({t, Act::BusCut, 1}); s.events.push_back({back, Act::BusCut, 0}); break;
            case 4: s.events.push_back({t, Act::Power, float(whole(0, 1))}); break;
            case 5: s.events.push_back({t, Act::Setpoint, float(whole(32, 56)) / 2}); break;
            case 6: s.events.push_back({t, Act::Precondition, float(whole(0, 1))}); break;
            case 7: s.events.push_back({t, Act::Outside, float(whole(-20, 42))}); break;
            case 8: s.events.push_back({t, Act::Clear, 1}); break;
        }
    }
    std::stable_sort(s.events.begin(), s.events.end(), [](auto& a, auto& b) { return a.at < b.at; });
    return s;
}

std::string describe(const Event& e) {
    std::ostringstream o;
    o << e.at << "s  ";
    const bool on = e.value > 0;
    switch (e.act) {
        case Act::Power: o << "climate turned " << (on ? "on" : "off"); break;
        case Act::Precondition: o << "precondition turned " << (on ? "on" : "off"); break;
        case Act::Setpoint: o << "target set to " << e.value << " C"; break;
        case Act::Fan: o << "fan set to " << e.value; break;
        case Act::Clear: o << "driver pressed clear"; break;
        case Act::FrontUnplug: o << "front sensor " << (on ? "unplugged" : "plugged back in"); break;
        case Act::RearUnplug: o << "rear sensor " << (on ? "unplugged" : "plugged back in"); break;
        case Act::RearDrift: o << "rear sensor now wrong by " << e.value << " C"; break;
        case Act::BusCut: o << "CAN bus " << (on ? "cut" : "reconnected"); break;
        case Act::Outside: o << "outside becomes " << e.value << " C"; break;
        case Act::Sun: o << "sun becomes " << e.value << " W"; break;
    }
    return o.str();
}

void save(const Scenario& s, const std::string& path) {
    std::ofstream f(path);
    f << "start " << s.startC << " outside " << s.outsideC << " sun " << s.sunW << " seconds " << s.seconds << "\n";
    for (auto& e : s.events) f << e.at << " " << kActs[int(e.act)] << " " << e.value << "\n";
}
Scenario load(const std::string& path) {
    std::ifstream f(path);
    std::string w, act;
    Scenario s;
    if (!(f >> w >> s.startC >> w >> s.outsideC >> w >> s.sunW >> w >> s.seconds))
        throw std::runtime_error("could not read a drive from " + path);
    Event e;
    while (f >> e.at >> act >> e.value) {
        const auto it = std::find(std::begin(kActs), std::end(kActs), act);
        if (it == std::end(kActs)) throw std::runtime_error("unknown event: " + act);
        e.act = Act(it - std::begin(kActs));
        s.events.push_back(e);
    }
    return s;
}

Player::Player(Scenario s) : s_(std::move(s)) {
    rig.cabin.outsideC = s_.outsideC;
    rig.cabin.sunW = s_.sunW;
    rig.cabin.reset(s_.startC);
}

void Player::apply(const Event& e) {
    const bool on = e.value > 0;
    switch (e.act) {
        case Act::Power: wanted.power = on; break;
        case Act::Precondition: wanted.precondition = on; break;
        case Act::Setpoint: wanted.setpointC = e.value; break;
        case Act::Fan: wanted.fanLevel = int(e.value); break;
        case Act::Clear: wanted.clearFault = true; break;
        case Act::FrontUnplug: rig.frontUnplugged = on; break;
        case Act::RearUnplug: rig.rearUnplugged = on; break;
        case Act::RearDrift: rig.rearDriftC = e.value; break;
        case Act::BusCut: busCut = on; break;
        case Act::Outside: rig.cabin.outsideC = e.value; break;
        case Act::Sun: rig.cabin.sunW = e.value; break;
    }
    calm_ = 0;
}

bool Player::step() {
    const float now = float(tick_) * kDt;
    if (now >= s_.seconds) return false;
    ++tick_;
    justHappened.clear();
    wanted.clearFault = false;
    while (next_ < s_.events.size() && s_.events[next_].at <= now + 1e-4f) {
        justHappened.push_back(s_.events[next_]);
        apply(s_.events[next_++]);
    }
    if (!busCut) rig.hear(wanted);
    const State before = rig.out.state;
    rig.step(kDt);
    calm_ += kDt;
    if (broken_.empty()) checkRules(before);
    return true;
}

// These rules know nothing about how the controller works inside. They only
// judge what it did, so they stay honest when the code changes.
void Player::checkRules(State before) {
    const Outputs& o = rig.out;
    const auto front = rig.front(), rear = rig.rear();
    const float age = rig.commandAge - kDt;
    const bool pushing = o.heater > 0 || o.cooler > 0;
    auto in01 = [](float x) { return x >= 0 && x <= 1; };     // also rejects NaN

    if (!in01(o.heater) || !in01(o.cooler) || !in01(o.fan)) broken_ = "an output left the range 0 to 1";
    else if (o.heater > 0 && o.cooler > 0) broken_ = "heater and cooler ran at the same time";
    else if (pushing && (!front || !rear)) broken_ = "kept heating or cooling with a sensor unplugged";
    else if (pushing && age > ClimateController::kCommandTimeout + 0.1f) broken_ = "kept heating or cooling after losing the screen";
    else if (before == State::Fault && o.state != State::Fault && !rig.command.clearFault) broken_ = "a fault cleared itself without the driver";
    else if (o.heater > 0 && front && rear && std::min(*front, *rear) > rig.command.setpointC + 2) broken_ = "heated a cabin that was already too hot";
    else if (o.cooler > 0 && front && rear && std::max(*front, *rear) < rig.command.setpointC - 2) broken_ = "cooled a cabin that was already too cold";
    else if (calm_ > 90 && o.state != State::Fault && !busCut && !rig.frontUnplugged && !rig.rearUnplugged && rig.rearDriftC == 0
             && (wanted.power || wanted.precondition) && rig.cabin.canReach(wanted.setpointC)
             && std::fabs(rig.cabin.cabinC - wanted.setpointC) > 2) broken_ = "cabin was still uncomfortable after 90 calm seconds";
}
