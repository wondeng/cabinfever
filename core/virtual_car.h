#pragma once
#include <optional>
#include <string>
#include "bus.h"
#include "scenario.h"

// The car's side of the CAN bus: listens for commands, runs one controller
// step, reports back. Used by climate_node and by the all in one screen.
class VirtualCar {
public:
    explicit VirtualCar(Bus& bus);
    VirtualCar(Bus& bus, Scenario replay);
    bool tick();                         // one 50 ms step, false when a replay ends
    const Rig& rig() const { return player_ ? player_->rig : live_; }
    const std::optional<Player>& replay() const { return player_; }
private:
    void listen();
    void report();
    Bus& bus_;
    Rig live_;
    std::optional<Player> player_;
    bool cut_ = false;
    bool heardCommand_ = false;
    uint8_t counter_ = 0, heard_ = 0;
};
