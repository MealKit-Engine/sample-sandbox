#pragma once

#include "sim/World.h"

#include "mealkit/core/Reflect.h"
#include "mealkit/scene/Scene.h"

#include <array>

// View tuning: assets/view.tuning (edited in the "View" tab of the editor [Tuning] panel). Holds display-only values (camera, colors, effects).
// Not in the content hash, so it changes immediately even during multiplayer play. The view side (view/) reads it with ctx.viewTuning<ViewTuning>().
// Can't be read from sim/ (SimCheck blocks view/ headers). Game rule values are in sim/Tuning.h.
namespace sandbox {

using mealkit::Color;

// Default third-person camera when the scene has no active virtual camera (scene virtual_camera objects override it)
inline mealkit::scene::VirtualCameraFields defaultFollowCamera() {
    mealkit::scene::VirtualCameraFields f;
    f.yaw = 45.8f;
    f.pitch = 31.5f;
    f.collisionRadius = 0.3f;
    return f;
}

// Camera behind the menu/lobby: slowly circles the arena center
inline mealkit::scene::VirtualCameraFields defaultMenuCamera() {
    mealkit::scene::VirtualCameraFields f;
    f.body = mealkit::scene::CameraBody::Orbit;
    f.distance = 28.8f;
    f.yaw = 45.8f;
    f.pitch = 31.5f;
    f.orbitSpeed = 4.6f;
    return f;
}

MEALKIT_STRUCT(CameraTuning) {
    MEALKIT_FIELD(f32, nearPlane, 0.1f, "Near plane (m)");
    MEALKIT_FIELD(f32, farPlane, 1000.0f, "Far plane (m)");
    MEALKIT_FIELD(mealkit::scene::VirtualCameraFields, fallback, defaultFollowCamera(), "Default camera (scenes without a virtual camera)");
    MEALKIT_FIELD(mealkit::scene::VirtualCameraFields, menu, defaultMenuCamera(), "Camera behind the menu");
    MEALKIT_FIELD(std::string, introCutscene, "intro", "Countdown cutscene (assets/cutscenes/<name>.cutscene, empty: none)");
    MEALKIT_FIELD(std::string, resultsCamera, "results", "Camera of the result (name of a virtual camera in the scene)");
    MEALKIT_FIELD(f32, carTurn, 2.5f, "How fast the camera swings around behind the car (1/s, 0: never)");
};

// The buggy (tools/make_sample_models.py in the engine)
MEALKIT_STRUCT(CarLook) {
    MEALKIT_FIELD(std::string, body, "models/props/buggy.glb", "Car body model");
    MEALKIT_FIELD(std::string, wheel, "models/props/buggy_wheel.glb", "Wheel model (its axle along x)");
    MEALKIT_FIELD(Color, color, (Color::rgb(245, 150, 40)), "Color of an empty car (a driven one has its driver's color)");
    MEALKIT_FIELD(f32, dustEvery, 0.12f, "Tire dust: time between two puffs (s)");
};

// Character appearance (a combination of boxes. Switch to a model when model assets exist)
MEALKIT_STRUCT(PawnLook) {
    MEALKIT_FIELD(Vec3, bodySize, (Vec3{0.8f, 1.8f, 0.8f}), "Body size (m)");
    MEALKIT_FIELD(Vec3, visorOffset, (Vec3{0.0f, 0.45f, 0.4f}), "Face position (from the body)");
    MEALKIT_FIELD(Vec3, visorSize, (Vec3{0.5f, 0.18f, 0.12f}), "Face size (m)");
    MEALKIT_FIELD(Color, visorColor, (Color::rgb(30, 30, 36)), "Face color");
    MEALKIT_FIELD(Color, aiColor, (Color::rgb(150, 150, 160)), "AI character color");
    MEALKIT_FIELD(f32, turnMinSpeed, 0.5f, "Slowest speed that turns the character (m/s)");
    MEALKIT_FIELD(f32, markerHeight, 1.6f, "Marker over my character: height (m)");
    MEALKIT_FIELD(f32, markerSize, 0.3f, "Marker over my character: size (m)");
    MEALKIT_FIELD(f32, markerSpin, 3.0f, "Marker over my character: spin (rad/s)");
    MEALKIT_FIELD(Color, markerColor, (Color::rgb(255, 230, 80)), "Marker over my character: color");
    MEALKIT_FIELD(f32, hitFlash, 0.8f, "Flash when pushed: strength (0..1)");
    MEALKIT_FIELD(f32, hitFlashSeconds, 0.2f, "Flash when pushed: fades out in (s)");
    // Skinned model (if empty, box body + face). Feet are at the origin, drawn footOffset below the body center
    MEALKIT_FIELD(std::string, model, "models/characters/rig_figure.glb", "Character model (skinned, empty: a box)");
    MEALKIT_FIELD(f32, footOffset, 0.9f, "Body center to the feet (m)");
    MEALKIT_FIELD(std::string, animSet, "pawn", "Animation state set (assets/animation/<set>.anim)");
    MEALKIT_FIELD(f32, tint, -1.0f, "Player color on the model (0: the model's own colors, 1: full, -1: full only on a model without textures)|range=-1..1");
};

MEALKIT_STRUCT(ShockwaveLook) {
    MEALKIT_FIELD(f32, seconds, 0.35f, "Spreads for (s)");
    MEALKIT_FIELD(mealkit::u32, segments, 16, "Pieces of the ring");
    MEALKIT_FIELD(f32, startThickness, 0.3f, "Thickness at the start (m)");
    MEALKIT_FIELD(f32, endThickness, 0.05f, "Thickness at the end (m)");
    MEALKIT_FIELD(f32, groundOffset, 0.05f, "Height above the ground (m)");
    MEALKIT_FIELD(f32, spawnRadius, 1.2f, "Spawn ring size (m)");
    MEALKIT_FIELD(f32, bounceRadius, 2.0f, "Jump pad ring size (m)");
    MEALKIT_FIELD(Color, color, (Color::rgb(255, 240, 200)), "Color");
};

// How water looks (view/Water.cpp): the surface and what is around it, and the camera below it
MEALKIT_STRUCT(WaterLook) {
    MEALKIT_FIELD(bool, reflection, true, "Mirror reflections on the water (draws the scene once more, high graphics quality only)");
    MEALKIT_FIELD(f32, caustics, 0.7f, "Light patterns on the bottom under water (0: off)");
    MEALKIT_FIELD(f32, wetBand, 0.25f, "Looks wet this far above the water (m, 0: off)");
    MEALKIT_FIELD(Vec3, underColor, (Vec3{0.015f, 0.11f, 0.15f}), "Underwater color (linear)");
    MEALKIT_FIELD(f32, underFog, 0.11f, "Underwater fog density (1/m)");
    MEALKIT_FIELD(f32, underVignette, 0.35f, "Underwater dark edges (0..1)");
    MEALKIT_FIELD(f32, underWobble, 0.006f, "Underwater wobble (part of the screen height, 0: off)");
};

// Moves only my character's appearance ahead (hides input delay, the simulation is unchanged): drawn ahead by my inputs sent but not yet executed
MEALKIT_STRUCT(PredictionLook) {
    MEALKIT_FIELD(bool, enabled, true, "On");
    MEALKIT_FIELD(f32, maxOffset, 1.5f, "Farthest from the confirmed position (m, keeps a missed crash from jumping far)");
    MEALKIT_FIELD(f32, follow, 14.0f, "How fast it follows (1/s, higher: sooner)");
};

using PlayerColors = std::array<Color, mealkit::session::kMaxPlayers>;
using PropColors = std::array<Color, kPropColorCount>;

MEALKIT_STRUCT(ViewTuning) {
    MEALKIT_FIELD(CameraTuning, camera, {}, "Camera");
    MEALKIT_FIELD(PawnLook, pawn, {}, "Character look");
    MEALKIT_FIELD(CarLook, car, {}, "Car look");
    MEALKIT_FIELD(ShockwaveLook, shockwave, {}, "Shockwave");
    MEALKIT_FIELD(PredictionLook, prediction, {}, "Moving my character ahead of the host");
    MEALKIT_FIELD(WaterLook, water, {}, "Water");
    MEALKIT_FIELD(PlayerColors, playerColors,
                  (PlayerColors{Color::rgb(66, 135, 245), Color::rgb(235, 64, 52), Color::rgb(52, 199, 89),
                                Color::rgb(250, 204, 21), Color::rgb(168, 85, 247), Color::rgb(236, 72, 153),
                                Color::rgb(20, 184, 166), Color::rgb(249, 115, 22)}),
                  "Player color");
    MEALKIT_FIELD(f32, nameTagHeight, 2.1f, "Name tag height (above the character's feet, m)");
    MEALKIT_FIELD(mealkit::u32, badPingMs, 150, "Ping shown as bad (red) from here (ms)");
    MEALKIT_FIELD(PropColors, propColors,
                  (PropColors{Color::rgb(232, 98, 82), Color::rgb(245, 176, 65), Color::rgb(92, 172, 238),
                              Color::rgb(120, 200, 120), Color::rgb(190, 120, 220), Color::rgb(236, 236, 230)}),
                  "Crate colors");
};

} // namespace sandbox
