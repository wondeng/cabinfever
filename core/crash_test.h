#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include "scenario.h"

struct Crash {
    uint32_t seed = 0;
    std::string rule;       // which safety rule broke
    size_t eventsBefore = 0;
    Scenario smallest;      // the shortest version that still breaks it
};
// Runs random drives until one breaks a safety rule. Empty means none did.
std::optional<Crash> crashTest(uint32_t firstSeed, uint32_t drives);
