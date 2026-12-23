#pragma once
// A two mass thermal model: a coil that heats or cools, and the cabin air.
// The coil keeps its heat after power is cut, which is what causes overshoot.
struct CabinModel {
    float cabinC = 5.0f, coilC = 5.0f;
    float frontSensorC = 5.0f, rearSensorC = 5.0f;
    float outsideC = 5.0f, sunW = 0.0f;

    static constexpr float kHeaterW = 60.0f, kCoolerW = 45.0f;
    static constexpr float kCabinJperC = 60.0f, kCoilJperC = 6.0f;
    static constexpr float kLeakWperC = 0.8f;

    void reset(float startC);
    void step(float heater, float cooler, float fan, float dt);
    bool canReach(float setpointC) const;   // is the target physically possible?
};
