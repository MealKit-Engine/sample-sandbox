#pragma once

#include "ai/sim/Utility.h" // source module modules/ai
#include "mealkit/core/Math.h"
#include "mealkit/core/Reflect.h"
#include "mealkit/sim/Fracture.h"
#include "mealkit/sim/Movement.h"
#include "mealkit/sim/NavGrid.h"
#include "vehicle/sim/Vehicle.h" // source module modules/vehicle

// Game tuning values: assets/game.tuning (edited in the editor [Tuning] panel). The World copies it at match start and reads it as world.tuning.
// In multiplayer it's fixed at match start and goes into the content hash (peers using different values are rejected).
// In editor solo play, changing values applies immediately (World::setTuning).
// Values that differ per map (areas, counts, heights) go in scene objects (sim/Objects.h), values with many rows of the same shape (box kinds) in tables (sim/Tables.h),
// and display-only values in view/ViewTuning.h (docs/CODING_MODEL.md "Where to put numbers").
namespace sandbox {

// A small open buggy, but as heavy as a truck: it has to plough through this arena's 2000 boxes (about 150 kg each)
inline vehicle::Tuning defaultBuggy() {
    vehicle::Tuning t;
    t.halfSize = {0.75f, 0.3f, 1.5f};
    t.mass = 3000.0f;
    t.topSpeed = 22.0f;
    t.acceleration = 20.0f;
    t.grip = 2.2f;
    t.braking = 22.0f;
    t.drive = vehicle::Drivetrain::All;
    t.fastSteering = 0.2f;
    t.wheelRadius = 0.4f;
    t.axleFront = 1.05f;
    t.axleRear = 1.05f;
    t.wheelSide = 0.8f;
    t.springFrequency = 2.2f;
    t.rollResistance = 0.9f;
    t.recoverAfter = mealkit::Ticks::seconds(1.0f);
    return t;
}

MEALKIT_STRUCT(Tuning) {
    // Match (countdown, rounds, score limit and teams are matchflow's settings in assets/game.compose)
    MEALKIT_FIELD(mealkit::u32, lives, 0, "Lives (0: endless. To knock out a side that has lost all of them, also turn on matchflow's elimination in game.compose)|group=Match");
    // Movement (engine movement modes, mealkit/sim/Movement.h: the mode is per body kind in tables/bodies.table)
    MEALKIT_FIELD(mealkit::sim::MoveTuning, move, {}, "Movement|group=Movement and gravity");
    MEALKIT_FIELD(mealkit::Vec3, gravity, (mealkit::Vec3{0.0f, -20.0f, 0.0f}), "Gravity (m/s²)");
    // Pushing
    MEALKIT_FIELD(mealkit::f32, pushRadius, 7.0f, "Push range|range=0..30|unit=m");
    MEALKIT_FIELD(mealkit::f32, pushSpeed, 18.0f, "Push speed, sideways|range=0..60|unit=m/s");
    MEALKIT_FIELD(mealkit::f32, pushLift, 7.0f, "Push speed, upward|range=0..30|unit=m/s");
    MEALKIT_FIELD(mealkit::Ticks, knockdown, mealkit::Ticks::seconds(1.2f), "A pushed ragdoll lies on the ground this long (s)");
    MEALKIT_FIELD(mealkit::f32, pushSpin, 8.0f, "Push spin|range=0..30|unit=rad/s");
    // Combat (max health and effect 1, the daze a push applies, are settings in assets/game.compose)
    MEALKIT_FIELD(mealkit::u32, pushDamage, 10, "Push damage (at 0 health the character respawns as after a fall)|group=Combat");
    // Respawn/AI
    MEALKIT_FIELD(mealkit::Ticks, respawn, mealkit::Ticks::seconds(1.5f), "Respawn delay (s)|group=Respawn and AI");
    MEALKIT_FIELD(mealkit::u32, aiPawns, 2, "AI characters");
    MEALKIT_FIELD(mealkit::Ticks, aiThink, mealkit::Ticks::seconds(1.3333f), "AI thinks this often (s)");
    MEALKIT_FIELD(mealkit::f32, aiSpeedScale, 0.7f, "AI move speed (times the player's)|range=0..2");
    MEALKIT_FIELD(mealkit::f32, aiPatrolReach, 0.8f, "AI patrol: a point counts as reached this close|unit=m");
    MEALKIT_FIELD(mealkit::u32, aiPatrolStep, 3000, "AI patrol: way to the next point|unit=mm");
    MEALKIT_FIELD(mealkit::f32, aiTargetMin, 4.0f, "AI targets: nearest|unit=m");
    MEALKIT_FIELD(mealkit::f32, aiTargetMax, 14.0f, "AI targets: farthest|unit=m");
    MEALKIT_FIELD(mealkit::u32, aiJumpOneIn, 4, "Chance that the AI jumps when it picks a new target (1 in N)");
    MEALKIT_FIELD(mealkit::u32, aiPushOneIn, 3, "Chance that the AI pushes when it picks a new target (1 in N)");
    MEALKIT_FIELD(mealkit::sim::NavBakeSettings, nav, {}, "AI pathfinding grid");
    MEALKIT_FIELD(ai::Tuning, ai, {}, "AI module (thinking, holding on, memory)");
    MEALKIT_FIELD(mealkit::f32, aiSightRange, 18.0f, "AI sight range|unit=m");
    MEALKIT_FIELD(mealkit::f32, aiSightAngle, 140.0f, "AI sight angle (degrees, both sides together)|range=10..360|unit=°");
    MEALKIT_FIELD(mealkit::f32, aiChaseRange, 20.0f, "Chasing scores higher within this distance|unit=m");
    MEALKIT_FIELD(mealkit::u32, aiWanderScore, 300, "Wander score (1000 is 1.0, against the chase and flee scores)|range=0..1000");
    MEALKIT_FIELD(mealkit::f32, aiFleeDistance, 10.0f, "Distance kept when fleeing|unit=m");
    MEALKIT_FIELD(mealkit::f32, pushNoise, 12.0f, "A push is heard this far away|unit=m");
    MEALKIT_FIELD(mealkit::u32, aiPathsPerTick, 2, "AI path searches per tick (in controller order)");
    MEALKIT_FIELD(mealkit::u32, aiPathExpand, 4096, "Most cells one path search looks at");
    MEALKIT_FIELD(bool, navDebug, false, "Draw the pathfinding grid and AI paths (debug)");
    // Character bodies
    MEALKIT_FIELD(mealkit::f32, pawnHalfHeight, 0.9f, "Character half height|group=Character body|unit=m");
    MEALKIT_FIELD(mealkit::f32, pawnRadius, 0.45f, "Character radius|unit=m");
    MEALKIT_FIELD(mealkit::f32, pawnMass, 80.0f, "Character mass|unit=kg");
    MEALKIT_FIELD(mealkit::f32, spawnSpacing, 1.2f, "Step aside this far when there are more players than spawn points (m)");
    // Cars (the scene's CarSpawn objects)
    MEALKIT_FIELD(vehicle::Tuning, car, defaultBuggy(), "Car|group=Car");
    MEALKIT_FIELD(mealkit::f32, carReach, 3.0f, "Distance to get into a car|range=0..10|unit=m");
    MEALKIT_FIELD(mealkit::f32, carPushed, 0.4f, "How much a push moves a car (1: as much as a crate)|range=0..2");
    MEALKIT_FIELD(mealkit::Ticks, carJump, mealkit::Ticks::seconds(0.5f), "A landing counts as a jump after this long in the air (s)");
    MEALKIT_FIELD(mealkit::u32, questEffect, 4, "Effect for finishing a quest (number in game.compose's effects, 0: none)");
    // Things that break (the scene's Breakable objects, engine mealkit/sim/Fracture.h)
    MEALKIT_FIELD(mealkit::sim::BreakTuning, breaking, {}, "Breakable object|group=Breakable object");
    // Scene
    MEALKIT_FIELD(mealkit::f32, solidFriction, 0.8f, "Friction of the scene's solids|group=Scene|range=0..2");
    MEALKIT_FIELD(mealkit::f32, padBelow, 0.3f, "Jump pad: detects this far below its top (m)");
    MEALKIT_FIELD(mealkit::f32, padAbove, 0.4f, "Jump pad: detects this far above its top (m)");
    // View notifications (material for sound/effects. Not part of the state)
    MEALKIT_FIELD(mealkit::f32, impactSpeed, 3.0f, "Slowest crash that is reported|group=Reports to the view|unit=m/s");
    MEALKIT_FIELD(mealkit::u32, impactsPerTick, 8, "Most crashes reported per tick (the hardest ones)");
};

} // namespace sandbox
