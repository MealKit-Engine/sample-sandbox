#pragma once

#include "mealkit/asset/ModelCache.h"
#include "mealkit/core/Composition.h"
#include "mealkit/core/Math.h"
#include "mealkit/core/Random.h"
#include "mealkit/session/Session.h"
#include "mealkit/physics/PhysicsWorld.h"
#include "mealkit/scene/Scene.h"
#include "matchflow/sim/MatchFlowSystem.h" // source module modules/matchflow, composed in assets/game.compose
#include "mealkit/sim/Fracture.h"
#include "mealkit/sim/Movement.h"
#include "mealkit/sim/NavGrid.h"
#include "mealkit/sim/Pool.h"
#include "mealkit/sim/TickEvents.h"
#include "mealkit/sim/TickTimer.h"
#include "mealkit/sim/Water.h"
#include "ai/sim/Perception.h" // source module modules/ai (G3): brain, awareness, route, noises
#include "ai/sim/Patrol.h"
#include "ai/sim/Route.h"
#include "ai/sim/Utility.h"
#include "cooldown/sim/Cooldown.h" // source module modules/cooldown (docs/MODULES.md)
#include "quest/sim/Quest.h"       // source module modules/quest: each player's quests (sim/Quests.cpp)
#include "vehicle/sim/VehicleSystem.h" // source module modules/vehicle: the cars (sim/Cars.cpp), composed under `kind Car`
#include "effects/sim/Effects.h"   // the combat kit (tags, stats, effects, health) is composed under `kind Pawn`
#include "sim/Objects.h"
#include "sim/Tables.h"
#include "sim/Tuning.h"

#include <vector>

// Deterministic simulation of the sandbox game (physics: Jolt).
// sim/ folder rules (checked by SimCheck at build time): no CRT trig, real time, rand, renderer/platform headers, or mutable global state.
// Physics bodies are always created in the same order, and forces applied in the same order.
// State is declared with MEALKIT_FIELD: the hash (desync detection), snapshots (rewind/shadow simulation), and the editor [State] panel use the declarations as is.
// Undeclared members are excluded from the hash/snapshots, so values that persist across ticks must be MEALKIT_FIELDs.
// Objects created and destroyed mid-match use Pool<T>, "after N ticks" uses TickTimer, and things to tell the view use world.events (docs/CODING_MODEL.md).
namespace sandbox {

using mealkit::f32;
using mealkit::i8;
using mealkit::Quat;
using mealkit::u32;
using mealkit::u64;
using mealkit::u8;
using mealkit::Vec3;

inline constexpr u32 kPropColorCount = 6; // number of box colors (the colors themselves are in view tuning view/ViewTuning.h)

inline constexpr u8 kButtonJump = 1;
inline constexpr u8 kButtonPush = 2;
inline constexpr u8 kButtonUse = 4;   // gets into the nearest car, or out of the one it drives
inline constexpr u8 kButtonDrive = 8; // moveX and moveZ are steering and gas instead of a world direction. The player's screen sets it while
                                      // it shows a car being driven: walking input still on its way when somebody gets in must not steer

inline constexpr u8 kButtonDive = 16; // swims down while held (jump swims up)

// Player input sent over the network (8 bytes).
// The client computes the move direction relative to the camera and quantizes it as a world direction → no trig needed in the simulation.
struct GameInput {
    i8 moveX = 0; // -127..127
    i8 moveZ = 0;
    u8 buttons = 0;
    u8 reserved[5] = {};
};
static_assert(sizeof(GameInput) == mealkit::session::kInputBytes);

// ---------------------------------------------------------------- Players and characters (docs/ROADMAP.md "Separating players and characters")
// PlayerSlot: a connected person. Persists through the match (score etc.).
// Pawn: a body in the world. Disappears when it falls, and a new one appears on respawn.
// Controller: connects a slot (person) or AI to a Pawn. Changed only via possess/unpossess (sim/Pawns.cpp).
using mealkit::sim::Id;
using mealkit::sim::TickTimer;
struct Controller;
struct Pawn;
struct Car;

enum class PawnKind : u8 { Runner }; // the movement mode comes from the body kind (tables/bodies.table movement)
enum class ControllerKind : u8 { None, Player, AI };
enum class AiState : u32 { Wander, Chase, Flee }; // ai::Brain::state of an AI controller (decided in sim/Pawns.cpp thinkAI)

MEALKIT_STRUCT(Pawn) {
    MEALKIT_FIELD(PawnKind, kind, PawnKind::Runner, "Kind");
    MEALKIT_FIELD(Id<Controller>, owner, {}, "Controller that steers it");
    MEALKIT_FIELD(Vec3, position, {}, "Position");
    MEALKIT_FIELD(Vec3, velocity, {}, "Velocity");
    MEALKIT_FIELD(mealkit::sim::Mover, mover, {}, "Movement (mode, physics body, on the ground)");
    MEALKIT_FIELD(Id<Car>, car, {}, "Car it drives"); // while driving it has no body of its own (mover is empty) and position is the seat
};

// A car (vehicle module). Made from the scene's CarSpawn objects at match start and never destroyed: one that falls comes back to its place
MEALKIT_STRUCT(Car) {
    MEALKIT_FIELD(vehicle::Car, drive, {}, "Car (body, wheels, steering)");
    MEALKIT_FIELD(Vec3, position, {}, "Position");
    MEALKIT_FIELD(Quat, rotation, {}, "Rotation");
    MEALKIT_FIELD(Id<Pawn>, driver, {}, "Driver");
    MEALKIT_FIELD(Vec3, home, {}, "Starting place");
    MEALKIT_FIELD(f32, homeYaw, 0.0f, "Starting direction (radians)");
};

MEALKIT_STRUCT(Controller) {
    MEALKIT_FIELD(ControllerKind, kind, ControllerKind::None, "Kind");
    MEALKIT_FIELD(u32, slot, 0, "Player slot"); // kind == Player
    MEALKIT_FIELD(u32, spawnIndex, 0, "Spawn number");
    MEALKIT_FIELD(Id<Pawn>, pawn, {}, "Pawn it controls"); // if none, waiting to respawn (spectating)
    MEALKIT_FIELD(TickTimer, respawn, {}, "Respawn");
    MEALKIT_FIELD(ai::Brain, brain, {}, "AI brain (state 0: wanders, 1: chases, 2: flees)");
    MEALKIT_FIELD(ai::Awareness, aware, {}, "What the AI knows (target, last position)");
    MEALKIT_FIELD(ai::Route, route, {}, "AI route");
    MEALKIT_FIELD(ai::Patrol, patrol, {}, "AI patrol (way along the path)");
    MEALKIT_FIELD(TickTimer, retarget, {}, "AI picks its next target");
    MEALKIT_FIELD(Vec3, facing, {}, "Direction the AI looks in");
};

MEALKIT_STRUCT(PlayerSlot) {
    MEALKIT_FIELD(bool, connected, false, "Connected");
    MEALKIT_FIELD(u32, body, 0, "Body (row of bodies.table, match start data)");
    MEALKIT_FIELD(u32, team, 0, "Team");
    MEALKIT_FIELD(u32, falls, 0, "Falls");
    MEALKIT_FIELD(u32, score, 0, "Round score"); // +1 when another side's player falls
    MEALKIT_FIELD(u32, lives, 0, "Lives left (unused when the tuning value lives is 0)");
    MEALKIT_FIELD(quest::Log, quests, {}, "Quests (tables/quests.table)");
    MEALKIT_FIELD(f32, driven, 0.0f, "Way driven that quests haven't counted yet (m)");
    MEALKIT_FIELD(Id<Controller>, controller, {}, "Controller");
};

// Scattered boxes
MEALKIT_STRUCT(Prop) {
    MEALKIT_FIELD(Vec3, position, {}, "Position");
    MEALKIT_FIELD(Quat, rotation, {}, "Rotation");
    MEALKIT_FIELD(Vec3, halfExtents, {}, "Half size");
    MEALKIT_FIELD(u32, colorIndex, 0, "Color number"); // 0..kPropColorCount-1
    MEALKIT_FIELD(mealkit::physics::BodyId, body, mealkit::physics::kInvalidBody, "Physics body");
};

// The scene's jump pads (created from the scene at match start)
MEALKIT_STRUCT(Pad) {
    MEALKIT_FIELD(Vec3, center, {}, "Center");
    MEALKIT_FIELD(Vec3, halfExtents, {}, "Half size");
    MEALKIT_FIELD(f32, power, 0.0f, "Jump power");
    MEALKIT_FIELD(u32, cooldownTicks, 0, "Cooldown");
    MEALKIT_FIELD(mealkit::sim::TickTimer, ready, {}, "Ready again");
};

// Simulation → view notifications (sound/effects/shake). sim/ only writes them and never reads.
// It's a field declaration, so the editor [Feedback] panel shows kind names and fields, and the feedback table (assets/game.feedback) chooses feedback by kind name.
MEALKIT_ENUM(EventKind, u8, Push, Bounce, Spawn, Fall, Jump, Impact, Countdown, MatchStart, MatchEnd, RoundEnd,
             CarEnter, CarLeave, CarLand, QuestStep, QuestDone, Break);
inline constexpr u8 kNoPlayer = 0xFF;

MEALKIT_STRUCT(GameEvent) {
    MEALKIT_FIELD(EventKind, kind, EventKind::Push, "Kind");
    MEALKIT_FIELD(u8, player, kNoPlayer, "Player slot (255: AI)");
    MEALKIT_FIELD(Id<Pawn>, pawn, {}, "Pawn (Push)"); // The Pawn that pushed (a position can't tell two apart)
    MEALKIT_FIELD(Vec3, position, {}, "Position");
    MEALKIT_FIELD(f32, value, 0.0f, "Push: range (m), Impact: speed of approach (m/s), Countdown: seconds left, Car landing: seconds in the air, Break: number of pieces");
};

inline GameEvent makeEvent(EventKind kind, u8 player, Vec3 position, f32 value, Id<Pawn> pawn = {}) {
    GameEvent e;
    e.kind = kind;
    e.player = player;
    e.pawn = pawn;
    e.position = position;
    e.value = value;
    return e;
}
inline constexpr u32 kMaxEventsPerTick = 64;
inline constexpr u32 kMaxPlatforms = 16; // lifts and moving platforms of a scene

// Match phase (matchflow module modules/matchflow, composed under `kind Match`, driven by sim/Match.cpp): nobody moves outside Playing. The screen flow
// opens the results screen at Results. Read it with matchFlow(state).
using MatchPhase = matchflow::FlowPhase;

// The whole simulation state (the real state of physics bodies is inside PhysicsWorld; positions/rotations are copied here every tick).
// The view draws by interpolating the WorldState of the previous tick and this tick.
MEALKIT_STRUCT(WorldState) {
    MEALKIT_FIELD(u32, tick, 0, "Tick");
    MEALKIT_FIELD(u32, playerCount, 0, "Player count");
    MEALKIT_ARRAY(PlayerSlot, mealkit::session::kMaxPlayers, slots, "Player slot");
    MEALKIT_FIELD(mealkit::sim::Pool<Controller>, controllers, {}, "Controller");
    MEALKIT_FIELD(mealkit::sim::Pool<Pawn>, pawns, {}, "Pawn");
    MEALKIT_FIELD(mealkit::Pcg32, aiRng, {}, "AI random numbers");
    MEALKIT_FIELD(ai::NoiseList, noises, {}, "Recent sounds (heard by the AI)");
    MEALKIT_FIELD(mealkit::sim::Pool<Prop>, props, {}, "Crates");
    MEALKIT_FIELD(mealkit::sim::Pool<Pad>, pads, {}, "Jump pad");
    MEALKIT_FIELD(mealkit::sim::Pool<Car>, cars, {}, "Car");
    // By platform slot. State, because the number of players at the start decides which bodies these are: who joins later starts with another number
    MEALKIT_ARRAY(mealkit::physics::BodyId, kMaxPlatforms, platformBodies, "Lift bodies");
    MEALKIT_FIELD(mealkit::sim::Pool<mealkit::sim::Breakable>, breakables, {}, "Breakable object");
    MEALKIT_FIELD(mealkit::sim::Pool<mealkit::sim::BreakPiece>, pieces, {}, "Broken pieces");
    MEALKIT_FIELD(mealkit::systems::ComponentStore, parts, {}, "Module components (assets/game.compose)");
};

// The whole simulation. sim/ system functions (Systems.h) take only this (World&).
struct World {
    World() = default;
    World(const World&) = delete;
    World& operator=(const World&) = delete;

    // physicsThreads = 0 matches the core count (results are independent of thread count).
    // Collision objects with models collide with the convex hull of the model's vertices.
    // Box count is the sum of the scene's box spawn areas (PropSpawnArea.count). If propOverride isn't 0, set to that count (--bodies, performance measurement).
    // Pool capacities are set at match start: boxes = box count, controllers = players + AI, Pawns = controllers × 2.
    // propKinds: box kind table (app/ reads it from tables/props.table and passes it)
    // playerBodies: bodies.table row index per player (loadout, 0 if none)
    // composition, flowRows, questRows: assets/game.compose, tables/flow.table and tables/quests.table (the app reads them)
    void reset(u64 seed, u32 playerCount, u32 propOverride, const Tuning& tuning,
               const mealkit::sim::Table<PropKind>& propKinds, const mealkit::sim::Table<BodyKind>& bodyKinds,
               const std::vector<u32>& playerBodies, const mealkit::scene::Scene& scene, mealkit::asset::ModelCache& models,
               u32 tickRate, const mealkit::systems::Composition& composition, const mealkit::sim::Table<FlowRow>& flowRows,
               const mealkit::sim::Table<QuestRow>& questRows, u32 physicsThreads = 0);
    // Takes the rows of tables/quests.table: at match start, and when they are edited during solo play (progress stays)
    void setQuests(const mealkit::sim::Table<QuestRow>& rows);
    // Changes tuning mid-match (editor solo play only: in multiplayer, differing per peer would desync)
    void setTuning(const Tuning& value);
    void step(const mealkit::session::TickInputs& inputs);
    u64 hash() const;
    u32 activeBodies() const { return physics.activeBodyCount(); }

    // Data decided at match start (from the project tick rate, scene, and tuning)
    u32 tickRate = 30;
    f32 tickDt = 1.0f / 30.0f; // const-ok: default (reset sets it from the project tick rate)
    struct PropSpawn {
        Vec3 min, max; // box spawn area
        u32 count = 0;
        u32 kind = 0; // row index in propKinds
    };
    std::vector<Vec3> spawns;
    std::vector<PropSpawn> propSpawns;
    Vec3 arenaMin, arenaMax; // match area (MatchArea): width/depth = AI/box range, bottom = death, top = dropping boxes again
    Tuning tuning;
    mealkit::sim::Table<PropKind> propKinds; // box kinds (a table that goes into the content hash)
    mealkit::sim::Table<BodyKind> bodyKinds; // character body kinds (a player slot's body is the row index)
    mealkit::sim::Table<QuestRow> questRows; // quest texts and numbers, and the rules compiled from them
    quest::Book quests;
    struct CarSpawnPoint {
        Vec3 position; // on the ground
        f32 yaw = 0.0f;
    };
    std::vector<CarSpawnPoint> carSpawns; // the scene's CarSpawn objects
    // Scene solids a `joint` object makes dynamic: the view draws them at their physics pose instead of the placed one (same on every peer, not state)
    struct LinkedSolid {
        u32 entity = 0; // scene object id
        mealkit::physics::BodyId body = mealkit::physics::kInvalidBody;
    };
    std::vector<LinkedSolid> linkedSolids;
    std::vector<mealkit::scene::ScenePath> paths; // scene `path` objects an AI patrols while wandering, without those of platforms (same on every peer, not state)
    struct PlatformBody { // the scene's Platform objects in scene order = component slot (kind Platform); where each is, is state
        u32 entity = 0;   // scene object id
        mealkit::scene::ScenePath path;
    };
    std::vector<PlatformBody> platforms; // their bodies: state.platformBodies
    struct BreakSpot { // the scene's Breakable objects in scene order = slot in state.breakables
        u32 entity = 0; // scene object id
        Vec3 position;
        Quat rotation;
        Vec3 scale{1.0f, 1.0f, 1.0f};
        f32 toughness = 1.0f;
        bool moves = false;
        u32 shape = 0; // index in breakShapes
        std::string model;
        u32 color = 0xFFFFFFFFu;
    };
    std::vector<BreakSpot> breakSpots;
    std::vector<mealkit::sim::BreakShape> breakShapes; // one per model
    std::vector<mealkit::sim::WaterVolume> waters; // scene `water` objects (same on every peer, not state)
    mealkit::sim::NavGrid nav;          // AI pathfinding grid baked from the scene's static bodies at reset (same on every peer, not state)
    mealkit::sim::NavSearch navSearch;  // A* scratch memory (not state)

    // Runs the module systems of state.parts as assets/game.compose says (set up at reset, the same on every peer, not state)
    mealkit::systems::Runner systems;

    // State
    WorldState state;
    GameInput inputs[mealkit::session::kMaxPlayers] = {}; // this tick's inputs (filled at the start of step)
    mealkit::physics::PhysicsWorld physics;

    // This tick's view notifications (cleared at the start of step, not hashed)
    mealkit::sim::TickEvents<GameEvent, kMaxEventsPerTick> events;
};

// Lookups also used by the view side (read only)
// Phase, round and winners. Without matchflow in game.compose the match has no phases: always Playing, no rounds
matchflow::MatchFlow matchFlow(const WorldState& state);
// The Pawn a player slot currently controls (nullptr while waiting to respawn)
const Pawn* playerPawn(const WorldState& state, u32 slot);
// A value the composition gives the Pawn a player slot controls ("speed", "healthRatio"; ComponentStore::value). fallback without one
f32 playerValue(const WorldState& state, u32 slot, const char* output, f32 fallback);
// The car a player slot drives (nullptr on foot), and the one it would get into now (nullptr: none in reach, or driving)
const Car* playerCar(const WorldState& state, u32 slot);
const Car* carInReach(const World& world, u32 slot);
// Where a platform is at the end of the tick (its middle)
Vec3 platformPosition(const WorldState& state, const World::PlatformBody& platform, u32 slot);
// The push cooldown of the Pawn a player slot controls (nullptr while waiting to respawn)
const cooldown::Cooldown* playerPushCooldown(const WorldState& state, u32 slot);
// The player slot controlling a Pawn (kNoPlayer for AI or empty controllers)
u8 pawnPlayer(const WorldState& state, const Pawn& pawn);

} // namespace sandbox
