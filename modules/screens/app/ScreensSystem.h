// Vendored copy of module-screens 0.3.3; change it in that repo (tools\module.ps1 update), not here.
#pragma once

#include "screens/app/Flow.h"

#include "mealkit/core/Reflect.h"

// The registered system's numbers (app/ScreensSystem.cpp, docs/index.md "Designer surface"), for a game that turns the screen flow
// on in game.compose:
//   if (const screens::Tuning* t = world.systems.viewSettings<screens::Tuning>("screens")) screens::applyTuning(flow, *t);
namespace screens {

MEALKIT_STRUCT(Tuning) {
    MEALKIT_FIELD(mealkit::f32, resultsSeconds, 20.0f, "Results stay this long, then the host returns everyone to the lobby (s)");
    MEALKIT_FIELD(mealkit::f32, chatShowSeconds, 8.0f, "New chat lines stay on the HUD this long during a match (s)");
};

// Fills the numbers of what the game tells the flow every frame
inline void applyTuning(FlowGame& game, const Tuning& t) {
    game.resultsSeconds = t.resultsSeconds;
    game.chatShowSeconds = t.chatShowSeconds;
}

} // namespace screens
