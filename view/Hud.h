#pragma once

#include "sim/World.h"
#include "view/ViewTuning.h"

#include "mealkit/core/Reflect.h"
#include "screens/view/Chat.h" // source module modules/screens

#include <array>
#include <string>

// View models for game screen UI (mealkit/ui/Ui.h). The view side fills state → view model every frame, and assets/ui/*.ui binds by field name.
// The UI only reads these values (buttons fire actions; changes to the simulation are sent by GameSession as confirmed commands).
namespace sandbox {

MEALKIT_STRUCT(PlayerRowVm) {
    MEALKIT_FIELD(std::string, name, {}, "Name");
    MEALKIT_FIELD(mealkit::u32, falls, 0, "Falls");
    MEALKIT_FIELD(bool, you, false, "My row");
    MEALKIT_FIELD(mealkit::Color, color, {}, "Player color");
    MEALKIT_FIELD(mealkit::u32, ping, 0, "Round trip to the host (ms)");
    MEALKIT_FIELD(bool, pingGood, false, "Ping is shown (good)");
    MEALKIT_FIELD(bool, pingBad, false, "Ping is shown (bad)");
};

MEALKIT_VIEWMODEL(HudVm) {
    MEALKIT_FIELD(bool, devBuild, false, "Development build (shows debug buttons, never in an exported game)");
    MEALKIT_FIELD(mealkit::f32, time, 0.0f, "Match time left (s, time played in an endless match)");
    MEALKIT_FIELD(mealkit::u32, countdown, 0, "Countdown to the start (s, 0: none)");
    MEALKIT_FIELD(bool, go, false, "The match has just begun (shows Go!)");
    MEALKIT_FIELD(mealkit::f32, pushReady, 1.0f, "Push ready (0..1)");
    MEALKIT_FIELD(bool, alive, true, "My character is in the match");
    MEALKIT_FIELD(bool, driving, false, "Driving a car");
    MEALKIT_FIELD(mealkit::u32, carSpeed, 0, "Car speed (km/h)");
    MEALKIT_FIELD(bool, carNear, false, "A free car is within reach");
    MEALKIT_FIELD(mealkit::u32, totalFalls, 0, "Record: falls in all matches (save)");
    MEALKIT_FIELD(mealkit::u32, playMinutes, 0, "Record: time played (min, save)");
    MEALKIT_LIST(PlayerRowVm, players, mealkit::session::kMaxPlayers, "Players");
    MEALKIT_LIST(screens::ChatLineVm, chat, 5, "Chat (the newest lines, for a moment)");
    MEALKIT_FIELD(bool, chatOpen, false, "Typing a chat line");
    MEALKIT_FIELD(std::string, waiting, {}, "Player whose input the match waits for (a player setting turns it off)");
    MEALKIT_FIELD(std::string, chatDraft, {}, "Chat line being typed");
};

MEALKIT_VIEWMODEL(NameTagVm) {
    MEALKIT_FIELD(std::string, name, {}, "Name");
    MEALKIT_FIELD(bool, you, false, "Me");
    MEALKIT_FIELD(mealkit::Color, color, {}, "Player color");
    MEALKIT_FIELD(bool, hasHealth, false, "Has health (shows the health bar)");
    MEALKIT_FIELD(mealkit::f32, healthRatio, 1.0f, "Health (0..1)");
};

// State → HUD (every frame). roundLength: ticks (0 = no time limit). names: a name per player index (set in the lobby)
void fillHud(const World& world, u32 roundLength, u8 localPlayer, const ViewTuning& look,
             const std::array<std::string, mealkit::session::kMaxPlayers>& names, HudVm& vm);

} // namespace sandbox
