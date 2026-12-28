#pragma once

#include "sim/World.h"
#include "view/Camera.h"

#include "mealkit/input/Actions.h"

// Local controls (input actions move/jump/push/use, assets/input.bindings) → GameInput (8 bytes).
// The move direction is computed relative to the camera and quantized as a world direction.
// This is outside the simulation, so trig is fine (only the resulting bytes are sent).
namespace sandbox {

struct LocalInput {
    bool pushLatch = false;
    bool jumpLatch = false;
    bool useLatch = false;

    // Every frame: remembers buttons briefly pressed between ticks until the next tick
    void poll(const mealkit::input::Actions& actions);
    // Every tick: turns the current controls into input. Call clearLatches() after
    // driving: the stick is steering and gas, whatever way the camera looks, and jump is the handbrake
    GameInput sample(const mealkit::input::Actions& actions, const GameCamera& camera, bool driving) const;
    void clearLatches() { pushLatch = jumpLatch = useLatch = false; }
};

} // namespace sandbox
