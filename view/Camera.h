#pragma once

#include "sim/World.h"
#include "view/ViewTuning.h"

#include "camrig/view/CamrigSystem.h"
#include "mealkit/asset/Cutscene.h"
#include "mealkit/camera/Brain.h"
#include "mealkit/input/Actions.h"
#include "mealkit/platform/Window.h"
#include "mealkit/render/Renderer.h"

// Game camera: the engine camera brain (mealkit/camera/Brain.h) over the scene's virtual cameras, with the player's look/zoom input.
// Without virtual cameras in the scene, CameraTuning::fallback (third-person spring arm) follows my Pawn. Unrelated to the simulation.
namespace sandbox {

struct GameCamera {
    mealkit::camera::Brain brain;
    mealkit::asset::Cutscenes cutscenes; // assets/cutscenes/*.cutscene
    camrig::OrbitControl orbit; // source module modules/camrig

    void load(const mealkit::scene::Scene& flat, const CameraTuning& tuning);
    // Every frame: actions orbit (rotate with look while held), turn (rotate immediately, pad), zoom (zoom amount)
    // How far they turn and zoom is `use camrig` in assets/game.compose
    void control(mealkit::Window& window, const mealkit::input::Actions& actions, const mealkit::systems::Runner& systems);
    // Every frame at the wheel: swings around to behind the car, unless the player is turning the camera or it hardly rolls. perSecond: how fast
    void followCar(const Car& car, mealkit::f32 dt, mealkit::f32 perSecond);
    void release(mealkit::Window& window); // menus open: no turning
    // Moves the brain. target = my Pawn (nullptr while waiting to respawn), world for spring arm wall rays
    void update(const World& world, const Pawn* me, const mealkit::Vec3* target, mealkit::f32 dt, mealkit::f32 fov,
                mealkit::Vec3 shake, std::vector<std::string>& events);
    void apply(mealkit::render::Viewport viewport, const CameraTuning& tuning, mealkit::render::FrameParams& frame) const {
        brain.apply(viewport, tuning.nearPlane, tuning.farPlane, frame);
    }
    mealkit::f32 swing = 0.0f; // yaw followCar asked for since the last update (radians)
    mealkit::Vec3 forward() const { return brain.flatForward(); } // horizontal forward (move input → world direction)
};

} // namespace sandbox
