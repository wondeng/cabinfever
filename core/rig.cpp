#include "rig.h"

std::optional<float> Rig::front() const {
    if (frontUnplugged) return std::nullopt;
    return cabin.frontSensorC;
}
std::optional<float> Rig::rear() const {
    if (rearUnplugged) return std::nullopt;
    return cabin.rearSensorC + rearDriftC;
}
void Rig::hear(const Inputs& c) { command = c; commandAge = 0.0f; }

void Rig::step(float dt) {
    Inputs in = command;
    in.frontC = front();
    in.rearC = rear();
    in.secondsSinceCommand = commandAge;
    in.dt = dt;
    out = controller.step(in);
    cabin.step(out.heater, out.cooler, out.fan, dt);
    commandAge += dt;
    time += dt;
}
