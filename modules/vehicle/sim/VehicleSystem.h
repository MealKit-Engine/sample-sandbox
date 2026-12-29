// Vendored copy of module-vehicle 0.2.0; change it in that repo (tools\module.ps1 update), not here.
#pragma once

#include "vehicle/sim/Vehicle.h"

#include "mealkit/sim/TickTimer.h"

// The registered system's types (sim/VehicleSystem.cpp, docs/index.md "Designer surface"). A composed system can't reach the physics
// world, so the game still drives the car; the system turns what happens to it into events for flow rows, and gives the game an engine
// power that rows can change (a boost pad, mud).
namespace vehicle {

MEALKIT_STRUCT(RulesTuning) {
    MEALKIT_FIELD(mealkit::Ticks, minJump, mealkit::Ticks::seconds(0.3f), "Shorter hops don't count as landing (s)");
    MEALKIT_FIELD(mealkit::Ticks, minDrift, mealkit::Ticks::seconds(0.5f), "A drift counts from this long (s)");
    MEALKIT_FIELD(f32, driftSpeed, 5.0f, "Slower than this is no drift (m/s)|range=0..50");
};

// What the composed system keeps for one car
MEALKIT_STRUCT(Rules) {
    MEALKIT_FIELD(f32, speed, 0.0f, "Speed (m/s)");
    MEALKIT_FIELD(u32, landedAfter, 0, "Landed now, after this long in the air (ticks)");
    MEALKIT_FIELD(bool, recovered, false, "Turned itself over now");
    MEALKIT_FIELD(bool, sliding, false, "The rear tires slide");
    MEALKIT_FIELD(u32, driftTicks, 0, "Drifting for this long (ticks)");
    MEALKIT_FIELD(f32, power, 0.0f, "Engine power added (0.5: half as much again, below 0: weaker)");
    MEALKIT_FIELD(mealkit::sim::TickTimer, powerEnd, {}, "Added power ends at");
    MEALKIT_FIELD(bool, powerStays, false, "Added power stays until it is taken away");
};

// The game calls this after drive(), for the car's component
inline void report(Rules& rules, const Car& car, const DriveResult& result, const Tuning& t) {
    rules.speed = car.speed;
    if (result.landedAfter > rules.landedAfter) rules.landedAfter = result.landedAfter;
    rules.recovered = rules.recovered || result.recovered;
    rules.sliding = false;
    for (u32 w = 2; w < kWheels; ++w) rules.sliding = rules.sliding || (detail::used(t, w) && car.wheels[w].sliding);
}

// The car's numbers with engine power `power` (1: as they are; the output "enginePower" of the composed system)
inline Tuning powered(Tuning t, f32 power) {
    power = detail::clamp(power, 0.0f, 10.0f); // const-ok: a broken table must not fling cars away
    t.acceleration *= power;
    t.topSpeed *= power;
    if (t.topSpeed < 1.0f) t.topSpeed = 1.0f; // const-ok: drive() divides by it
    return t;
}

} // namespace vehicle
