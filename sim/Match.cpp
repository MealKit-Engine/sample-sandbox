// Match flow: the matchflow module decides the phases (waiting → countdown → playing → round end → results). It is composed under
// `kind Match` in assets/game.compose, where its rules are edited. The system sees only its own component, so updateMatch writes the
// PlayerSlot scoreboard into it and steps it itself (Runner::stepByGame), and this file calls the game's own functions on each phase change.
// All peers reach the same phase on the same tick (state.parts). The screen flow (app/) only reads the phase.
#include "sim/Systems.h"

namespace sandbox {
namespace {

// New round: clear round scores, refill lives, and put everyone back at the spawn points (the first round's Pawns come from World::reset)
void onRoundStart(World& world) {
    WorldState& s = world.state;
    for (u32 i = 0; i < s.playerCount; ++i) {
        s.slots[i].score = 0;
        s.slots[i].lives = world.tuning.lives;
    }
    const u32 round = matchFlow(s).round;
    if (round > 1) {
        resetCars(world);
        resetBreakables(world);
        for (auto [id, c] : s.controllers) {
            const Id<Pawn> pawn = c.pawn;
            unpossess(world, id);
            if (s.pawns.alive(pawn)) s.pawns.destroy(pawn); // the body is deleted at the end of the tick
            c.respawn = {};                                  // respawnPawns makes a new one this tick
        }
    }
    world.events.push(makeEvent(EventKind::MatchStart, kNoPlayer, {}, static_cast<f32>(round)));
}

void onRoundEnd(World& world) {
    const u32 winner = matchFlow(world.state).roundWinner;
    world.events.push(makeEvent(EventKind::RoundEnd, kNoPlayer, {}, winner == matchflow::kNoSide ? -1.0f : static_cast<f32>(winner)));
}

void onMatchEnd(World& world) { world.events.push(makeEvent(EventKind::MatchEnd, kNoPlayer, {}, 0.0f)); }

// Tells the system who is playing and steps it
void stepMatch(World& world) {
    WorldState& s = world.state;
    matchflow::Match* match = s.parts.edit<matchflow::Match>("Match", 0, "matchflow");
    if (!match) return; // not in game.compose: no phases (matchFlow)
    match->present = match->alive = 0;
    for (u32 i = 0; i < s.playerCount; ++i) {
        if (s.slots[i].connected) match->present |= 1u << i;
        if (!slotOut(world, i)) match->alive |= 1u << i;
        match->score[i] = s.slots[i].score;
    }
    const MatchPhase before = match->flow.phase;
    world.systems.stepSystem(s.parts, s.tick, "matchflow");
    onPhaseChange(world, before);
}

} // namespace

matchflow::MatchFlow matchFlow(const WorldState& state) {
    if (const matchflow::Match* match = state.parts.find<matchflow::Match>("Match", 0, "matchflow")) return match->flow;
    matchflow::MatchFlow endless;
    endless.phase = MatchPhase::Playing;
    return endless;
}

void onPhaseChange(World& world, MatchPhase before) {
    const MatchPhase phase = matchFlow(world.state).phase;
    if (phase == before) return;
    switch (phase) {
    case MatchPhase::Playing: onRoundStart(world); break;
    case MatchPhase::RoundEnd: onRoundEnd(world); break;
    case MatchPhase::Results: onMatchEnd(world); break;
    case MatchPhase::Waiting:
    case MatchPhase::Countdown: break;
    }
}

void startMatch(World& world) {
    WorldState& s = world.state;
    for (u32 i = 0; i < s.playerCount; ++i) s.slots[i].lives = world.tuning.lives;
    stepMatch(world); // the first transition (countdown, or straight into a round)
}

void updateMatch(World& world) {
    WorldState& s = world.state;
    stepMatch(world);
    const matchflow::MatchFlow flow = matchFlow(s);
    if (flow.phase == MatchPhase::Countdown) { // 3, 2, 1
        const u32 left = flow.phaseEnd.remaining(s.tick);
        if (left > 0 && left % world.tickRate == 0)
            world.events.push(makeEvent(EventKind::Countdown, kNoPlayer, {}, static_cast<f32>(left / world.tickRate)));
    }
}

bool matchPlaying(const World& world) { return matchFlow(world.state).phase == MatchPhase::Playing; }

bool slotOut(const World& world, u32 slot) { return world.tuning.lives > 0 && world.state.slots[slot].lives == 0; }

// A player fell during play: one point to every connected player of another side, one life lost
void onPlayerFell(World& world, u32 slot) {
    WorldState& s = world.state;
    ++s.slots[slot].falls;
    matchflow::MatchRules sides; // only who plays for whom
    if (const matchflow::Tuning* t = world.systems.matchSettings<matchflow::Tuning>("matchflow")) sides.teamCount = t->teamCount, sides.coop = t->coop;
    const u32 side = matchflow::matchSide(sides, slot);
    for (u32 i = 0; i < s.playerCount; ++i)
        if (s.slots[i].connected && matchflow::matchSide(sides, i) != side) ++s.slots[i].score;
    if (s.slots[slot].lives > 0) --s.slots[slot].lives;
}

} // namespace sandbox
