// Vendored copy of module-camrig 0.3.2; change it in that repo (tools\module.ps1 update), not here.
#pragma once

#include "camrig/view/Orbit.h"

#include "mealkit/core/Reflect.h"

// The registered system's numbers (view/CamrigSystem.cpp, docs/index.md "Designer surface"), for a game that turns the camera
// controls on in game.compose:
//   const camrig::Tuning* t = world.systems.viewSettings<camrig::Tuning>("camrig");
//   orbit.control(ctx.window, ctx.actions, t ? camrig::orbitSettings(*t) : camrig::OrbitSettings{});
namespace camrig {

MEALKIT_STRUCT(Tuning) {
    MEALKIT_FIELD(mealkit::f32, sensitivity, 0.005f, "Radians per look unit (mouse pixel, stick rate)");
    MEALKIT_FIELD(mealkit::f32, zoomStep, 0.5f, "Distance per zoom step (m)");
};

// What view code passes to OrbitControl::control from the composed numbers
inline OrbitSettings orbitSettings(const Tuning& t) { return {t.sensitivity, t.zoomStep}; }

} // namespace camrig
