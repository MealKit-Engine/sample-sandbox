#include "view/Camera.h"

#include <algorithm>
#include <cmath>

using namespace mealkit;

namespace sandbox {

void GameCamera::load(const scene::Scene& flat, const CameraTuning& t) {
    brain.load(flat);
    brain.setFallback(t.fallback);
    cutscenes.load();
}

void GameCamera::control(Window& window, const input::Actions& actions, const systems::Runner& systems) {
    const camrig::Tuning* t = systems.viewSettings<camrig::Tuning>("camrig");
    orbit.control(window, actions, t ? camrig::orbitSettings(*t) : camrig::OrbitSettings{}); // camrig module: orbit/turn/look/zoom actions
}

void GameCamera::followCar(const Car& car, f32 dt, f32 perSecond) {
    if (orbit.orbiting() || car.drive.speed < 2.0f) return; // backwards too: looking where the car points is how it was
    const Vec3 ahead = vehicle::forward(car.rotation), look = forward();
    const f32 behind = std::atan2(ahead.x, ahead.z) - std::atan2(look.x, look.z);
    swing = std::remainder(behind, 2.0f * kDetPi) * std::min(1.0f, dt * perSecond);
}

void GameCamera::release(Window& window) { orbit.release(window); }

void GameCamera::update(const World& world, const Pawn* me, const Vec3* target, f32 dt, f32 fov, Vec3 shake,
                        std::vector<std::string>& events) {
    camera::BrainInput in = orbit.take(dt, target, fov); // the turn and zoom gathered since last frame
    in.look.x += swing;
    swing = 0.0f;
    in.shake = shake;
    const Car* car = me ? world.state.cars.get(me->car) : nullptr;
    const physics::BodyId ignore = car ? car->drive.body : me ? me->mover.body : physics::kInvalidBody;
    in.ray = [&world, ignore](Vec3 from, Vec3 to, f32& fraction) { // view-side query, changes nothing
        physics::RayHit hit;
        if (!world.physics.castRay(from, to - from, hit, ignore)) return false;
        fraction = hit.fraction;
        return true;
    };
    brain.update(in, &events);
}

} // namespace sandbox
