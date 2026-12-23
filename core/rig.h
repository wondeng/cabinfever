#pragma once
#include "cabin_model.h"
#include "climate_controller.h"

// The whole virtual car: controller + cabin + anything you have broken.
struct Rig {
    CabinModel cabin;
    ClimateController controller;
    Inputs command;                 // the last command the controller heard
    Outputs out;
    float commandAge = 0.0f;
    double time = 0.0;

    bool frontUnplugged = false, rearUnplugged = false;
    float rearDriftC = 0.0f;

    std::optional<float> front() const;
    std::optional<float> rear() const;
    void hear(const Inputs& c);     // a good command frame arrived
    void step(float dt);
};
