#include "virtual_car.h"

VirtualCar::VirtualCar(Bus& bus) : bus_(bus) { live_.cabin.reset(live_.cabin.outsideC); }
VirtualCar::VirtualCar(Bus& bus, Scenario replay) : bus_(bus), player_(std::in_place, std::move(replay)) {}

void VirtualCar::listen() {
    CanFrame f;
    while (bus_.receive(f)) {
        if (player_) continue;           // a replay ignores the screen
        protocol::Command c;
        protocol::Lab lab;
        if (protocol::decode(f, lab)) {
            // Lab frames get through even while the bus is "cut". Otherwise
            // there would be no way to reconnect it.
            live_.frontUnplugged = lab.frontUnplugged;
            live_.rearUnplugged = lab.rearUnplugged;
            live_.rearDriftC = lab.rearDriftC;
            live_.cabin.outsideC = lab.outsideC;
            live_.cabin.sunW = lab.sunW;
            cut_ = lab.busCut;
        } else if (!cut_ && protocol::decode(f, c)) {
            // The rolling counter must advance in the forward half of the
            // 8-bit sequence space. Equal or older frames are not a heartbeat.
            const uint8_t advance = uint8_t(c.counter - heard_);
            if (heardCommand_ && (advance == 0 || advance >= 128)) continue;
            live_.hear(c.in);
            heard_ = c.counter;
            heardCommand_ = true;
        }
    }
}

void VirtualCar::report() {
    ++counter_;
    if (cut_) return;
    const Rig& r = rig();
    bus_.send(protocol::encode(protocol::Status{r.out.state, r.out.fault, r.front(), r.rear(), counter_}));
    bus_.send(protocol::encode(protocol::OutputsMsg{r.out.heater, r.out.cooler, r.out.fan, r.cabin.coilC, heard_, counter_}));
}

bool VirtualCar::tick() {
    listen();
    if (player_) {
        if (!player_->step()) return false;
        cut_ = player_->busCut;
    } else {
        live_.step(Player::kDt);
    }
    report();
    return true;
}
