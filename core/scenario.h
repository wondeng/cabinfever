#pragma once
#include <string>
#include <vector>
#include "rig.h"

// A drive is a starting point plus a list of timed events. Same drive, same
// result, every time.
enum class Act { Power, Precondition, Setpoint, Fan, Clear, FrontUnplug, RearUnplug, RearDrift, BusCut, Outside, Sun };
struct Event { float at = 0; Act act = Act::Power; float value = 0; };
struct Scenario { float startC = 5, outsideC = 5, sunW = 0, seconds = 120; std::vector<Event> events; };

Scenario randomDrive(uint32_t seed);
std::string describe(const Event& e);
void save(const Scenario& s, const std::string& path);
Scenario load(const std::string& path);

class Player {
public:
    static constexpr float kDt = 0.05f;
    explicit Player(Scenario s);
    bool step();                    // false when the drive is over
    // Empty while all safety rules hold, otherwise the rule that broke.
    const std::string& broken() const { return broken_; }
    Rig rig;
    bool busCut = false;
    Inputs wanted;                  // what the driver is asking for
    std::vector<Event> justHappened;
private:
    void apply(const Event& e);
    void checkRules(State before);
    Scenario s_;
    size_t next_ = 0;
    int tick_ = 0;
    float calm_ = 0;                // seconds since anything last changed
    std::string broken_;
};
