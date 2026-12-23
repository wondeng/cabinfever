#include "crash_test.h"

static std::string run(const Scenario& s) {
    Player p(s);
    while (p.broken().empty() && p.step()) {}
    return p.broken();
}

// Remove events one at a time for as long as the same rule still breaks.
static Scenario shrink(Scenario s, const std::string& rule) {
    for (bool smaller = true; smaller;) {
        smaller = false;
        for (size_t i = 0; i < s.events.size(); ++i) {
            Scenario t = s;
            t.events.erase(t.events.begin() + long(i));
            if (run(t) == rule) { s = t; smaller = true; break; }
        }
    }
    return s;
}

std::optional<Crash> crashTest(uint32_t firstSeed, uint32_t drives) {
    for (uint32_t i = 0; i < drives; ++i) {
        const Scenario s = randomDrive(firstSeed + i);
        const std::string rule = run(s);
        if (!rule.empty()) return Crash{firstSeed + i, rule, s.events.size(), shrink(s, rule)};
    }
    return std::nullopt;
}
