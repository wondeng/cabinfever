#include "cabin_model.h"

void CabinModel::reset(float c) { cabinC = coilC = frontSensorC = rearSensorC = c; }

void CabinModel::step(float heater, float cooler, float fan, float dt) {
    const float toAir = (0.5f + 3.0f * fan) * (coilC - cabinC);
    const float leak = kLeakWperC * (outsideC - cabinC);
    coilC += dt * (heater * kHeaterW - cooler * kCoolerW - toAir) / kCoilJperC;
    cabinC += dt * (toAir + leak + sunW) / kCabinJperC;
    // The front sensor sits near the vents, so it reacts faster than the rear.
    frontSensorC += dt * (cabinC - frontSensorC) / 1.0f;
    rearSensorC += dt * (cabinC - rearSensorC) / 2.5f;
}

bool CabinModel::canReach(float setpointC) const {
    const float need = kLeakWperC * (setpointC - outsideC) - sunW;
    return need > 0 ? need < 0.8f * kHeaterW : -need < 0.8f * kCoolerW;
}
