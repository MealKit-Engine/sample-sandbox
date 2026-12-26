// Vendored copy of module-matchflow 0.3.0; change it in that repo (tools\module.ps1 update), not here.
#pragma once

#include "matchflow/sim/MatchFlow.h"

#include "mealkit/core/Reflect.h"

// The registered system's types (sim/MatchFlowSystem.cpp, docs/index.md "Designer surface"): what a game reads and writes
// when it runs matchflow through module composition
namespace matchflow {

// Designer numbers: MatchRules, with times in seconds
MEALKIT_STRUCT(Tuning) {
    MEALKIT_FIELD(u32, minPlayers, 1, "Players needed to start");
    MEALKIT_FIELD(mealkit::Ticks, countdown, {}, "Countdown before each round (s, 0: none)");
    MEALKIT_FIELD(mealkit::Ticks, roundLength, {}, "Round time limit (s, 0: none)");
    MEALKIT_FIELD(mealkit::Ticks, roundEndDelay, {}, "Time the round result is shown (s)");
    MEALKIT_FIELD(u32, rounds, 1, "Best of this many rounds");
    MEALKIT_FIELD(u32, scoreLimit, 0, "Score that wins a round (0: none)");
    MEALKIT_FIELD(bool, elimination, false, "A round ends when one side is left");
    MEALKIT_FIELD(u32, teamCount, 0, "Teams (0 or 1: everyone alone)");
    MEALKIT_FIELD(bool, coop, false, "Everyone against the game");
};

// What the composed system keeps. The game writes the three player lines before the step (a bit per player slot, so it can
// say who is connected and who is still in the round) and reads `flow`.
MEALKIT_STRUCT(Match) {
    MEALKIT_FIELD(MatchFlow, flow, {}, "Flow");
    MEALKIT_FIELD(u32, present, 0, "Connected players (a bit per slot)");
    MEALKIT_FIELD(u32, alive, 0, "Players still in the round (a bit per slot)");
    MEALKIT_ARRAY(u32, session::kMaxPlayers, score, "Round score per player");
};

} // namespace matchflow
