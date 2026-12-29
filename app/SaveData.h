#pragma once

#include "mealkit/core/Reflect.h"
#include "mealkit/core/Types.h"

#include <string>

// Progress data (mealkit/game/Save.h): saves/progress.save in the user folder. Only records that persist outside matches; the simulation doesn't read it.
// Adding or removing fields still reads old files (missing fields get defaults). When a meaning changes, bump kSaveVersion and move it in migrate.
namespace sandbox {

inline constexpr mealkit::u32 kSaveVersion = 1;

MEALKIT_STRUCT(SaveData) {
    MEALKIT_FIELD(mealkit::u32, matchesStarted, 0, "Matches started");
    MEALKIT_FIELD(mealkit::u32, falls, 0, "My falls (all matches)");
    MEALKIT_FIELD(mealkit::u32, pushes, 0, "My pushes (all matches)");
    MEALKIT_FIELD(mealkit::f32, playSeconds, 0.0f, "Time played (s)");
    MEALKIT_FIELD(mealkit::u32, lobbyChoice, 0, "Body picked in the lobby (row of bodies.table, the next match's loadout)");
    MEALKIT_FIELD(std::string, playerName, {}, "My name in the lobby (empty: the account's or user's name)");
};

} // namespace sandbox
