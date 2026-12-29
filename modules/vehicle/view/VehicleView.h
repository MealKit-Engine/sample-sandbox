// Vendored copy of module-vehicle 0.2.0; change it in that repo (tools\module.ps1 update), not here.
#pragma once

#include "vehicle/sim/Vehicle.h"

// Where to draw the wheels and what to tell sounds, effects and the HUD (view only)
namespace vehicle {

// Which wheels there are to draw: all four, or 0 and 2 of a motorbike
inline bool hasWheel(const Tuning& t, u32 wheel) { return detail::used(t, wheel); }

struct WheelPose {
    Vec3 position; // the wheel's middle, world
    Quat rotation; // a wheel model whose axle is its x axis
};

// position and rotation are the body's drawn (interpolated) ones
inline WheelPose wheelPose(const Car& car, const Tuning& t, u32 wheel, Vec3 position, Quat rotation) {
    const Wheel& w = car.wheels[wheel];
    const Vec3 local = detail::mount(t, wheel) - Vec3{0, w.length, 0};
    const Quat turn = mealkit::detQuatFromAxisAngle({0, 1, 0}, wheel < 2 ? car.steer : 0.0f);
    return {position + rotate(rotation, local), rotation * turn * mealkit::detQuatFromAxisAngle({1, 0, 0}, w.turned)};
}

inline f32 kmPerHour(const Car& car) { return detail::absolute(car.speed) * 3.6f; }

// 0 standing to 1 at top speed, for the engine sound's pitch and a speedometer
inline f32 speedRatio(const Car& car, const Tuning& t) { return detail::clamp(detail::absolute(car.speed) / t.topSpeed, 0.0f, 1.0f); }

// 0 to 1: how many tires slide, for tire smoke and screeching
inline f32 skid(const Car& car, const Tuning& t) {
    u32 n = 0;
    for (const Wheel& w : car.wheels) n += w.sliding;
    return static_cast<f32>(n) / static_cast<f32>(wheelCount(t));
}

} // namespace vehicle
