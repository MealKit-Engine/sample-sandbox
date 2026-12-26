// Vendored copy of module-camrig 0.3.0; change it in that repo (tools\module.ps1 update), not here.
// Registers camrig for module composition (docs/index.md "Designer surface"): a view system, so composition turns it on and
// gives its numbers; nothing of it is simulation state
#include "camrig/view/Orbit.h"

#include "mealkit/core/SystemRegistry.h"

namespace camrig {

MEALKIT_STRUCT(Tuning) {
    MEALKIT_FIELD(mealkit::f32, sensitivity, 0.005f, "Radians per look unit (mouse pixel, stick rate)");
    MEALKIT_FIELD(mealkit::f32, zoomStep, 0.5f, "Distance per zoom step (m)");
};

// What view code passes to OrbitControl::control from the composed numbers
inline OrbitSettings orbitSettings(const Tuning& t) { return {t.sensitivity, t.zoomStep}; }

MEALKIT_SYSTEM(camrig, "camrig") {
    system.view = true;
    system.tuningType<Tuning>();
}

} // namespace camrig
