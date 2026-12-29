#pragma once

#include "sim/World.h"

#include "mealkit/sim/Commands.h"

// sim/ system functions. World::step() calls them directly in a fixed order (World.cpp). Each-runs-its-own-Update style isn't used.
// When systems need to notify each other, they call functions directly (e.g. controlPawns → pushProps).
namespace sandbox {

// Pawns.cpp
Vec3 spawnPosition(const World& world, u32 index);
void createControllers(World& world); // match start: one per player slot, then AI
void createBody(World& world, Id<Pawn> id, Pawn& p, const BodyKind* body); // at p.position: spawning, and getting out of a car
Id<Pawn> spawnPawn(World& world, const Vec3& position, const BodyKind* body); // body: movement mode, mass (nullptr = defaults)
const BodyKind* bodyOf(const World& world, u8 player); // a player's body kind (nullptr for AI or an empty table)
void possess(World& world, Id<Controller> controller, Id<Pawn> pawn);
void unpossess(World& world, Id<Controller> controller);
void respawnPawns(World& world);      // a new Pawn for controllers without one whose respawn wait has ended
void controlPawns(World& world);      // input/AI → movement mode (velocity, jump), push
void usePads(World& world);           // launches Pawns on jump pads upward
void removeFallenPawns(World& world); // removes fallen Pawns and waits for respawn
void sensePawns(World& world);        // physics results → position, velocity, grounded
void setPresence(World& world, const mealkit::sim::Presence& presence); // connect/disconnect mid-match (engine command)

// Cars.cpp
void spawnCars(World& world);           // match start: one per CarSpawn, in scene order
void useCar(World& world, Id<Pawn> pawn, Pawn& p, u8 player); // the use button: into the nearest free car, or out
void leaveCar(World& world, Pawn& p);   // empties the seat (the Pawn gets no body: useCar, or it is being removed)
void driveCars(World& world);           // input → engine, brakes, tires (before the physics step). Empty cars stand on their springs too
void pushCars(World& world, const Vec3& center, Id<Car> except = {}); // except: the car the pusher sits in
void recoverFallenCars(World& world);   // back to their places
void resetCars(World& world);           // a new round: all of them back, empty
void senseCars(World& world);           // physics results → position, rotation, and the drivers' seats

// Quests.cpp
enum class Deed : u8 { EnterCar, DriveMeters, JumpCar }; // what can count for a quest
void startQuests(World& world, u32 slot);               // a player joined: from the beginning
void countDeed(World& world, u32 slot, Deed deed, u32 amount);
void stepQuests(World& world);                          // time limits

// Breakables.cpp
void createBreakables(World& world, const mealkit::scene::Scene& level, mealkit::asset::ModelCache& models); // match start, in scene order
void pushBreakables(World& world, const Vec3& center);
void floatBreakables(World& world);
void stepBreakables(World& world);  // impacts, breaking, pieces whose time is over, positions (after the physics step)
void resetBreakables(World& world); // a new round: all whole again

// Platforms.cpp
void addSceneKinds(std::vector<const char*>& kinds);     // the scene object kinds with parts, for Runner::setup
void createPlatforms(World& world, const mealkit::scene::Scene& level); // match start, after every other body (and the nav grid: they are no floor)
void movePlatforms(World& world);                        // toward where the module says they are (before the physics step)

// Match.cpp
void startMatch(World& world);         // match start: waiting/countdown (World::reset)
void updateMatch(World& world);        // phase changes (at the start of step, after commands)
void onPhaseChange(World& world, MatchPhase before); // round start, round end, results: called wherever the phase can change
bool matchPlaying(const World& world); // in play (input/AI/scoring only then)
bool slotOut(const World& world, u32 slot); // out of lives this round (no respawn)
void onPlayerFell(World& world, u32 slot);  // scoring and lives (removeFallenPawns)

// Commands.cpp
inline constexpr u32 kMaxShockwavePushes = 8; // number of pushes one debug command can do (so a bad value doesn't stall)
void applyCommands(World& world, const mealkit::session::TickInputs& inputs); // confirmed commands (at the start of step)

// Props.cpp
void spawnProps(World& world, u64 seed); // count boxes per box spawn area (scene order, same random sequence)
void pushProps(World& world, const Vec3& center);
void recoverFallenProps(World& world);
void floatProps(World& world); // buoyancy and drag on boxes in the scene's water, in Pool slot order
void senseProps(World& world); // physics results → position, rotation

} // namespace sandbox
