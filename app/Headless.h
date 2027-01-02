#pragma once

#include "app/ProjectSettings.h"
#include "sim/Loadout.h"
#include "sim/World.h"

#include "mealkit/game/Headless.h"

// Headless entry point (mealkit/game/Headless.h): functions the engine calls when running only the World without window/renderer.
// The sandbox_headless executable is built from sim/ + app/Headless.cpp only → view/ and renderer headers aren't used here.
// GameSession (windowed game, editor) uses the same functions for match start and bot input.
namespace sandbox {

struct Headless {
    using World = sandbox::World;
    using TuningType = Tuning;
    using ProjectSettingsType = ProjectSettings;
    using LoadoutType = Loadout; // balance runs list each player's choice and its win rate

    // Match start: box count from the scene's box spawn areas (or matchData if not 0). Boxes don't grow mid-match, so Pool capacity = box count
    static void startWorld(World& world, const mealkit::game::MatchInfo& match, const Tuning& tuning,
                           const mealkit::scene::Scene& flatScene, mealkit::asset::ModelCache& models,
                           u32 physicsThreads);
    // The rule files a match runs on. startWorld reads them for a new match, reloadRules puts edited ones into a running match
    // (solo play: GameSession::reloadData). On false (errors say why) nothing changed
    struct Rules {
        mealkit::sim::Table<PropKind> propKinds;
        mealkit::sim::Table<BodyKind> bodyKinds;
        mealkit::sim::Table<FlowRow> flowRows;     // tables/flow.table: what the composed systems' events do
        mealkit::sim::Table<QuestRow> questRows;
        mealkit::systems::Composition composition; // game.compose: which module systems the match and the Pawns have
    };
    static bool loadRules(Rules& rules, std::vector<std::string>& errors);
    // The round of the match for the balance runs (mealkit/game/Rounds.h)
    static void round(const World& world, mealkit::game::RoundInfo& out);
    // Scripted input (--bot): walks in a circle and periodically pushes/jumps
    static mealkit::session::PlayerInput botInput(u32 tick, u8 player);
    // Bot confirmed commands: an occasional debug shockwave (puts the command channel into determinism tests)
    static void botCommands(u32 tick, u8 player, mealkit::session::Session& session);
    // Bot match start data: a different body per player (puts the loadout path into determinism tests)
    static void botLoadout(u8 player, mealkit::session::Session& session);
    // Learning-agent environment (--gym, mealkit/game/Gym.h): action = {moveX, moveZ, buttons} as input bytes (moveX/Z -127..127)
    // observation = this player's pawn {x, y, z, vx, vy, vz} + {score, falls, matchPhase}; reward = score - falls; done at Results
    static void gymObserve(const World& world, u8 player, std::vector<f32>& out);
    static f32 gymReward(const World& world, u8 player);
    static bool gymDone(const World& world);
    // Default port/player count from project settings
    static void defaults(mealkit::game::MatchOptions& options, const ProjectSettings& project);
};

} // namespace sandbox
