#include "view/LocalInput.h"

#include <algorithm>
#include <cmath>

using namespace mealkit;

namespace sandbox {
namespace {

i8 quantize(f32 v) { return static_cast<i8>(std::lround(std::clamp(v, -1.0f, 1.0f) * 127.0f)); }

} // namespace

void LocalInput::poll(const input::Actions& actions) {
    pushLatch |= actions.pressed("push");
    jumpLatch |= actions.pressed("jump");
    useLatch |= actions.pressed("use");
}

GameInput LocalInput::sample(const input::Actions& actions, const GameCamera& camera, bool driving) const {
    GameInput g;
    if (useLatch) g.buttons |= kButtonUse;
    if (pushLatch) g.buttons |= kButtonPush;
    if (driving) {
        const Vec2 wheel = actions.axis2("move");
        g.moveX = quantize(wheel.x);
        g.moveZ = quantize(wheel.y);
        g.buttons |= kButtonDrive;
        if (actions.down("jump")) g.buttons |= kButtonJump; // held only: a short press must not leave the handbrake on
        return g;
    }
    const Vec3 forward = camera.forward();
    const Vec3 right = cross(Vec3{0, 1, 0}, forward);
    const Vec2 stick = actions.axis2("move"); // length at most 1 (1 for keys, as far as tilted for sticks)
    const f32 amount = std::min(length(stick), 1.0f);
    const Vec3 move = normalize(forward * stick.y + right * stick.x) * amount;
    g.moveX = quantize(move.x);
    g.moveZ = quantize(move.z);
    if (jumpLatch || actions.down("jump")) g.buttons |= kButtonJump;
    if (actions.down("dive")) g.buttons |= kButtonDive;
    return g;
}

} // namespace sandbox
