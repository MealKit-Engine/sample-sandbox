#include "app/Headless.h"

#include "sim/Loadout.h"
#include "sim/Commands.h"

#include "mealkit/core/Composition.h"
#include "mealkit/core/Log.h"
#include "mealkit/data/Tables.h"
#include "mealkit/game/Loadout.h"
#include "mealkit/sim/Commands.h"

#include <algorithm>
#include <cmath>
#include <cstring>

using namespace mealkit;

namespace sandbox {
namespace {

constexpr u32 kDefaultBoxes = 2000; // box count without --match-data (--bodies for windowed games)

i8 quantize(f32 v) { return static_cast<i8>(std::lround(std::clamp(v, -1.0f, 1.0f) * 127.0f)); }

} // namespace

// Tables are read from files every match (per-match loading, docs/CODING_MODEL.md "Asset references and loading").
bool Headless::loadRules(Rules& rules, std::vector<std::string>& errors) {
    data::loadTable(rules.propKinds);
    data::loadTable(rules.bodyKinds);
    data::loadTable(rules.flowRows);
    data::loadTable(rules.questRows);
    return systems::loadComposition(rules.composition, errors);
}

// Box count is decided by the scene's box spawn areas. If matchData (--match-data, --bodies for windowed games) isn't 0, it's set to that count (performance measurement).
void Headless::startWorld(World& world, const game::MatchInfo& match, const Tuning& tuning,
                          const scene::Scene& flatScene, asset::ModelCache& models, u32 physicsThreads) {
    Rules rules;
    std::vector<std::string> problems;
    if (!loadRules(rules, problems))
        for (const std::string& problem : problems) MEALKIT_ERROR("%s", problem.c_str());
    std::vector<u32> bodies(match.playerCount, 0u); // match start data (players who didn't send one get the first body)
    for (u32 p = 0; p < match.playerCount; ++p) {
        Loadout l;
        if (game::readLoadout(match, p, l)) bodies[p] = l.body;
    }
    world.reset(match.seed, match.playerCount, match.matchData, tuning, rules.propKinds, rules.bodyKinds, bodies, flatScene, models,
                reflect::tickRate(), rules.composition, rules.flowRows, rules.questRows, physicsThreads); // tick rate: mealkit.project (goes into the content hash)
}

// Outside the simulation, so trig is fine (only the resulting bytes go in as input)
session::PlayerInput Headless::botInput(u32 tick, u8 player) {
    GameInput g;
    const f32 a = static_cast<f32>(tick) * 0.05f + static_cast<f32>(player) * 1.7f;
    g.moveX = quantize(std::sin(a));
    g.moveZ = quantize(std::cos(a));
    if ((tick + player * 11u) % 40u == 0) g.buttons |= kButtonPush;
    if ((tick + player * 7u) % 75u == 0) g.buttons |= kButtonJump;
    if ((tick + player * 31u) % 90u == 45u) g.buttons |= kButtonUse; // a car in reach: in, and out the next time
    g.buttons |= kButtonDrive;                                       // at the wheel the same circling steers. Nothing reads it on foot
    session::PlayerInput pi;
    std::memcpy(pi.bytes, &g, sizeof(g));
    return pi;
}

void Headless::botCommands(u32 tick, u8 player, session::Session& session) {
    if ((tick + player * 53u) % 300u == 150u) sim::sendCommand(session, DebugShockwave{});
}

void Headless::botLoadout(u8 player, session::Session& session) {
    Loadout l;
    l.body = player % 3u; // normal, light, heavy (bodies.table order)
    game::setLoadout(session, l);
}

// Gym hooks run outside the simulation and only read the state
void Headless::gymObserve(const World& world, u8 player, std::vector<f32>& out) {
    const WorldState& s = world.state;
    const PlayerSlot& slot = s.slots[player];
    const Controller* c = s.controllers.get(slot.controller);
    const Pawn* pawn = c ? s.pawns.get(c->pawn) : nullptr; // none while waiting to respawn: zeros
    if (pawn) out = {pawn->position.x, pawn->position.y, pawn->position.z, pawn->velocity.x, pawn->velocity.y, pawn->velocity.z};
    else out.assign(6, 0.0f);
    out.push_back(static_cast<f32>(slot.score));
    out.push_back(static_cast<f32>(slot.falls));
    out.push_back(static_cast<f32>(matchFlow(s).phase));
    const Car* car = playerCar(s, player); // at the wheel: 1, where the car points and its speed. On foot: zeros
    const Vec3 ahead = car ? vehicle::forward(car->rotation) : Vec3{};
    for (const f32 value : {car ? 1.0f : 0.0f, ahead.x, ahead.z, car ? car->drive.speed : 0.0f}) out.push_back(value);
}

f32 Headless::gymReward(const World& world, u8 player) {
    const PlayerSlot& slot = world.state.slots[player];
    return static_cast<f32>(slot.score) - static_cast<f32>(slot.falls); // cumulative: the trainer differences it
}

bool Headless::gymDone(const World& world) { return matchFlow(world.state).phase == MatchPhase::Results; }

void Headless::round(const World& world, game::RoundInfo& out) {
    const matchflow::MatchFlow flow = matchFlow(world.state);
    out = {flow.round, flow.phase == MatchPhase::Playing, flow.roundWinner}; // kNoSide is game::kNoWinner
    matchflow::MatchRules sides; // with teams the winner is a team: name its players, so each choice's wins are counted
    if (const matchflow::Tuning* t = world.systems.matchSettings<matchflow::Tuning>("matchflow")) sides.teamCount = t->teamCount, sides.coop = t->coop;
    for (u32 p = 0; p < world.state.playerCount; ++p)
        if (matchflow::matchSide(sides, p) == flow.roundWinner) out.winners |= 1u << p;
}

void Headless::defaults(game::MatchOptions& options, const ProjectSettings& project) {
    if (options.port == 0) options.port = project.defaultPort;
    if (options.maxPlayers == 0) options.maxPlayers = project.defaultMaxPlayers;
}

} // namespace sandbox

MEALKIT_HEADLESS_GAME(sandbox::Headless)
