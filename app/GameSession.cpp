#include "app/GameSession.h"
#include "app/Headless.h"
#include "sim/Loadout.h"
#include "sim/Commands.h"

#include "vehicle/view/VehicleView.h" // source module modules/vehicle

#include "mealkit/feedback/Feedback.h"
#include "mealkit/game/GameData.h"
#include "mealkit/game/LiveData.h"
#include "mealkit/game/Loadout.h"
#include "mealkit/game/Save.h"
#include "mealkit/loc/Strings.h"
#include "mealkit/platform/Window.h"
#include "mealkit/settings/Settings.h"
#include "mealkit/sim/Commands.h"
#include "mealkit/ui/Ui.h"

#if MEALKIT_DEBUG_UI
#include <imgui.h>
#endif

#include <algorithm>
#include <cstring>

using namespace mealkit;

namespace sandbox {
namespace {

// Lobby body choice in tables/bodies.table row order: the screens module's lobby options, named in assets/strings
constexpr const char* kBodyKeys[] = {"lobby.option1", "lobby.option2", "lobby.option3"};

// The editor and development builds have debug cheats (F8 and its HUD button, the F1 window); an exported game doesn't
#if MEALKIT_DEBUG_UI
constexpr bool kDevBuild = true;
#else
constexpr bool kDevBuild = false;
#endif
constexpr u8 kDebugKey = 0x77; // F8 (virtual key code)

u32 memberBody(const session::LobbyMember& member) {
    Loadout l;
    game::readLobbyLoadout(member, l);
    return l.body;
}

} // namespace

void GameSession::loadSave(const std::string& userFolder) {
    if (m_saveLoaded) return;
    game::readSave(m_save, userFolder, "progress", kSaveVersion);
    m_saveLoaded = true;
}

// Before the match: loadout (bots get a different body per player, humans the body chosen in the lobby = save). The lobby screen picks the body (modules/screens)
void GameSession::lobby(session::Session& session, const game::PlayOptions& options, const std::string& userFolder) {
    if (options.bot) {
        Headless::botLoadout(session.localPlayer(), session);
        return;
    }
    loadSave(userFolder);
    Loadout l;
    l.body = m_save.lobbyChoice;
    game::setLoadout(session, l);
}

bool GameSession::reloadData(std::vector<std::string>& errors) {
    if (!sim().started()) return false;
    Headless::Rules rules;
    if (!Headless::loadRules(rules, errors)) return false;
    bool ok = true;
    sim().modifyWorlds([&](World& world) { // the shadow World comes to the same answer as the real one
        errors.clear();
        ok = world.systems.reload(rules.composition, rules.flowRows, world.state.parts, world.state.tick, errors);
        if (!ok) return;
        game::updateRows(world.propKinds, rules.propKinds); // boxes and characters that exist keep the size and mass they were made with
        game::updateRows(world.bodyKinds, rules.bodyKinds);
        world.setQuests(rules.questRows);
    });
    return ok;
}

void GameSession::setScene(const scene::Scene& scene) {
    m_scene = scene::flattened(scene); // flattens the parent/child hierarchy to world coordinates (simulation and drawing only see the flat list)
    m_sceneSource = &scene;
    m_sceneDraw.load(m_scene, &reflect::moduleObjectTypes(), [](const scene::Entity& e) { return e.is<Platform>() || e.is<Breakable>(); }); // drawPlatforms, drawBreakables
}

void GameSession::start(game::GameContext& ctx, const scene::Scene& scene, const game::PlayOptions& options) {
    const session::Session& session = ctx.session;
    setScene(scene);
    m_options = options;
    Tuning tuning;
    game::loadTuning(reflect::typeOf<Tuning>(), &tuning, options.tuningPath);
    const game::MatchInfo match = game::matchInfo(session); // seed, player count, match data, per-player loadouts
    sim().start(options, game::tickDt(), [&](World& world, u32 physicsThreads) {
        Headless::startWorld(world, match, tuning, m_scene, ctx.models, physicsThreads); // same match start as headless
    });
    m_camera.load(m_scene, ctx.viewTuning<ViewTuning>().camera); // the scene's virtual cameras, assets/cutscenes/*.cutscene
    m_lastPhase = MatchPhase::Waiting;
    m_input.clearLatches();
    m_prediction.reset();
    m_effects = {};
    m_water.load(m_scene);
    m_view.anims.clear();
    m_view.animTime = -1.0;
    m_view.deforms.clear();
    m_view.animStates.load(); // assets/animation/<set>.anim (character animation states)
    m_hudVm = {};
    // Music (assets/sounds.events "music arena"): bass alone until the round starts, the tension parameter brings in drums and arpeggio
#if MEALKIT_HAS_AUDIO
    ctx.audio.setGlobalParam("tension", 0.0f);
    ctx.audio.playMusic("arena");
#endif
    loadSave(ctx.userFolder);
    ++m_save.matchesStarted;
    game::writeSave(m_save, ctx.userFolder, "progress", kSaveVersion);
    if (!ctx.ui.isOpen(m_hud)) m_hud = ctx.ui.open("ui/hud.ui");
    if (!ctx.ui.isOpen(m_nameTag)) m_nameTag = ctx.ui.openWorld("ui/nametag.ui");
    ctx.ui.bind(m_hud, m_hudVm);
    if (!ctx.ui.isOpen(m_tracker)) m_tracker = ctx.ui.open("ui/quest.ui");
    m_questVm = {};
    ctx.ui.bind(m_tracker, m_questVm);
}

#if MEALKIT_HAS_AUDIO
void GameSession::engineSounds(game::GameContext& ctx, bool on) {
    const World* world = sim().started() ? &sim().world() : nullptr;
    m_engines.resize(std::max<size_t>(m_engines.size(), world ? world->state.cars.capacity() : 0));
    for (u32 slot = 0; slot < m_engines.size(); ++slot) {
        const Car* car = nullptr;
        if (on && world)
            for (auto [id, c] : world->state.cars)
                if (id.slot == slot && world->state.pawns.alive(c.driver)) car = &c;
        audio::Handle& engine = m_engines[slot];
        if (!car) {
            ctx.audio.stop(engine, 0.3f);
            engine = {};
            continue;
        }
        if (!ctx.audio.playing(engine)) engine = ctx.audio.play("engine", car->position);
        ctx.audio.setPosition(engine, car->position);
        ctx.audio.setParam(engine, "speed", vehicle::speedRatio(car->drive, world->tuning.car));
    }
}

void GameSession::underwaterSound(game::GameContext& ctx, bool on) {
    if (on == m_underSoundOn) return;
    m_underSoundOn = on;
    ctx.audio.setSnapshot("underwater", on);
    if (on) m_underSound = ctx.audio.play("underwater", Vec3{});
    else ctx.audio.stop(m_underSound, 0.3f);
}
#endif

// Tires that lost their grip throw up dust (feedback row "Footstep" has the same dust)
void GameSession::skidDust(game::GameContext& ctx, const World& world, f64 dt) {
    const CarLook& look = ctx.viewTuning<ViewTuning>().car;
    if (dt <= 0.0 || m_viewTime < m_nextDust) return;
    m_nextDust = m_viewTime + look.dustEvery;
    for (auto [id, car] : world.state.cars)
        for (u32 w = 0; w < vehicle::kWheels; ++w)
            if (car.drive.wheels[w].sliding && vehicle::kmPerHour(car.drive) > 5.0f)
                ctx.feedback.play("Skid", vehicle::wheelPose(car.drive, world.tuning.car, w, car.position, car.rotation).position -
                                              Vec3{0.0f, world.tuning.car.wheelRadius, 0.0f});
}

// Match end (back to lobby, left, disconnected): discard the World and close match screens. The save remains
void GameSession::stop(game::GameContext& ctx) {
    sim().stop();
#if MEALKIT_HAS_AUDIO
    ctx.audio.stopMusic(1.0f);
    ctx.audio.setSnapshot("pause", false);
    underwaterSound(ctx, false);
    engineSounds(ctx, false);
#endif
    if (m_hud) ctx.ui.close(m_hud);
    if (m_nameTag) ctx.ui.close(m_nameTag);
    if (m_tracker) ctx.ui.close(m_tracker);
    m_hud = m_nameTag = m_tracker = 0;
    m_dialogue.stop(ctx.ui);
    m_flow.stop(ctx);
    m_frozen = false;
    game::writeSave(m_save, ctx.userFolder, "progress", kSaveVersion);
}

void GameSession::update(game::GameContext& ctx, f64 dt) {
    session::Session& session = ctx.session;
    const ViewTuning& look = ctx.viewTuning<ViewTuning>();
    loadSave(ctx.userFolder);
    // Screen flow: opens screens matching the session phase and handles buttons (menu/lobby/pause/results/chat)
    screens::FlowGame flow;
    flow.playerColors = look.playerColors;
    flow.choices = kBodyKeys;
    flow.memberChoice = memberBody;
    if (sim().started()) {
        const WorldState& s = sim().world().state;
        if (const screens::Tuning* t = sim().world().systems.viewSettings<screens::Tuning>("screens")) screens::applyTuning(flow, *t);
        flow.inMatch = true;
        flow.results = matchFlow(s).phase == MatchPhase::Results;
        flow.playerCount = s.playerCount;
        for (u32 i = 0; i < s.playerCount; ++i) flow.score[i] = s.slots[i].falls;
        flow.lowestFirst = true; // fewest falls wins
    }
    m_flow.update(ctx, flow, screens::saveFields(m_save), screens::hudChat(m_hudVm, m_hud), dt);
    if (m_flow.takeSaveChanged()) game::writeSave(m_save, ctx.userFolder, "progress", kSaveVersion);
    if (!sim().started()) {
        if (ctx.scene && ctx.scene != m_sceneSource) { // arena shown behind the menu
            setScene(*ctx.scene);
        }
        return;
    }

    const bool menuOpen = m_flow.blocksInput(); // during pause/chat/results: the character stands still and the camera stays
    if (!menuOpen && !m_camera.brain.blocksInput()) {
        m_camera.control(ctx.window, ctx.actions, sim().world().systems);
        m_input.poll(ctx.actions);
        // Debug cheats don't modify state directly; they're sent as confirmed commands (all peers process them on the same tick)
        // A fixed key in dev builds only: an action of input.bindings would show in the key settings of an exported game
        if (kDevBuild && ctx.window.input().keyPressed(kDebugKey)) sim::sendCommand(session, DebugShockwave{});
        if (ctx.actions.pressed("menu.settings")) ctx.settings.open(); // standard settings screen (the HUD's [Settings] button calls settings.open directly from the .ui)
    } else
        m_camera.release(ctx.window);
    const bool hitStop = ctx.feedback.hitStop(); // freezes only the view: view clock/effects/camera focus (the simulation continues)
    if (!hitStop) m_viewTime += dt;
    m_view.animStates.poll(dt); // edits to the .anim files apply while playing
    m_camera.cutscenes.poll(dt);
    m_effects.prune(m_viewTime, look.shockwave);

    // Every confirmed tick: build and send local input, and move tick events into view effects
    auto sample = [&](u32 tick) {
        GameInput gi = m_input.sample(ctx.actions, m_camera, playerCar(sim().world().state, session.localPlayer()) != nullptr);
        if (m_flow.blocksInput() || m_camera.brain.blocksInput()) gi = GameInput{}; // cutscenes block only input, never the simulation
        m_input.clearLatches();
        if (m_options.bot) {
            Headless::botCommands(tick, session.localPlayer(), session);
            return Headless::botInput(tick, session.localPlayer());
        }
        session::PlayerInput pi;
        std::memcpy(pi.bytes, &gi, sizeof(gi));
        return pi;
    };
    auto onTick = [&](const World& world) {
        bool saveNow = false;
        for (const GameEvent& e : world.events) {
            if (e.player == session.localPlayer() && e.kind == EventKind::Fall) ++m_save.falls, saveNow = true;
            if (e.player == session.localPlayer() && e.kind == EventKind::Push) ++m_save.pushes;
            m_effects.onEvent(e, m_viewTime, look.shockwave, world.tuning.pawnHalfHeight);
            onWorldEvent(e, world.state, m_viewTime, m_view); // flash on a pushed character
            ctx.feedback.trigger(e, session.localPlayer()); // sound/shake/flash/hitstop are decided by the feedback table
        }
        m_water.onTick(world, m_viewTime);
        for (const WaterView::Splash& s : m_water.splashes) ctx.feedback.play(s.row, s.position);
        m_water.splashes.clear();
        if (saveNow) game::writeSave(m_save, ctx.userFolder, "progress", kSaveVersion);
        // Staging from simulation phases: every peer sees the same tick, so shared cutscenes start together
        const MatchPhase phase = matchFlow(world.state).phase;
        if (phase != m_lastPhase) {
            if (phase == MatchPhase::Countdown && !look.camera.introCutscene.empty())
                m_camera.brain.playCutscene(m_camera.cutscenes, look.camera.introCutscene);
            if (phase == MatchPhase::Playing) m_camera.brain.stopCutscene(); // the countdown can be shorter than the clip
            m_camera.brain.setActive(look.camera.resultsCamera, phase == MatchPhase::Results); // game code only switches cameras on/off
            // Music follows the phase: full while playing, half at round end/results (with a stinger on the next bar, which ducks the music)
#if MEALKIT_HAS_AUDIO
            ctx.audio.setGlobalParam("tension", phase == MatchPhase::Playing ? 1.0f : phase >= MatchPhase::RoundEnd ? 0.5f : 0.0f);
            if (phase == MatchPhase::RoundEnd) ctx.audio.stinger("stinger", audio::Quantize::Bar);
#endif
            m_lastPhase = phase;
        }
        // Cutscenes flow rows ask for (camrig.cutscene in game.compose): after the staging above, so a row wins over it
        m_cutsceneCue.update(world.state.parts, m_camera.brain, m_camera.cutscenes);
    };
    if (!m_flow.pausesSimulation()) sim().update(session, dt, sample, onTick); // pause in solo play halts the match
#if MEALKIT_HAS_AUDIO
    ctx.audio.setSnapshot("pause", m_flow.blocksInput()); // menus over the match: music and effects muffled (snapshot "pause")
    underwaterSound(ctx, m_water.under);
    engineSounds(ctx, !m_flow.pausesSimulation());
#endif

    // Moving my character ahead: by my movement inputs sent but not yet executed (view only, only during play)
    const World& world = sim().world();
    const u8 me = session.localPlayer();
    if (const Car* car = playerCar(world.state, me); car && !menuOpen) m_camera.followCar(*car, static_cast<f32>(hitStop ? 0.0 : dt), look.camera.carTurn);
    skidDust(ctx, world, hitStop ? 0.0 : dt);
    m_prediction.begin();
    sim().forEachPendingInput([&](u32, const session::PlayerInput& in) { m_prediction.addInput(world, me, in); });
    m_prediction.update(static_cast<f32>(dt), look.prediction, matchFlow(world.state).phase == MatchPhase::Playing && playerPawn(world.state, me));

    // Game screen UI: state → view model, button actions (changes to the simulation go through confirmed commands)
    std::array<std::string, session::kMaxPlayers> names;
    for (u32 i = 0; i < names.size(); ++i) names[i] = screens::Flow::playerName(session, i);
    const matchflow::Tuning* rules = world.systems.matchSettings<matchflow::Tuning>("matchflow"); // from assets/game.compose
    fillHud(world, rules ? rules->roundLength.value : 0u, session.localPlayer(), look, names, m_hudVm);
    m_hudVm.devBuild = kDevBuild;
    // The tracker: the quest everyone shares while there is one (assets/quest, composed under `kind Match`), otherwise mine
    const quest::Quests* shared = quest::questsOf(world.state.parts);
    const quest::Files* files = world.systems.fileData<quest::Files>("quest");
    if (const u32 q = shared && files ? quest::tracked(shared->log, files->book) : quest::kNone; q != quest::kNone)
        quest::fill(m_questVm, shared->log, files->book, files->table, q, world.state.tick, ctx.strings);
    else
        quest::fill(m_questVm, world.state.slots[me].quests, world.quests, world.questRows, quest::tracked(world.state.slots[me].quests, world.quests),
                    world.state.tick, ctx.strings);
    // The dialogue box: what a player presses goes out as a confirmed command, so everyone sees the same conversation
    if (const auto press = m_dialogue.update(ctx.ui, ctx.strings, world.systems, world.state.parts, dt)) sim::sendCommand(session, *press);
#if MEALKIT_HAS_AUDIO
    m_dialogue.speak(ctx.audio, world.systems, world.state.parts, m_viewTime); // <<voice>> lines and the speaker's mouth
#endif
    m_save.playSeconds += static_cast<f32>(dt);
    m_saveTimer += dt;
    if (m_saveTimer >= 30.0) {
        m_saveTimer = 0.0;
        game::writeSave(m_save, ctx.userFolder, "progress", kSaveVersion);
    }
    // Network display for players (turned off in player settings): per-player ping, and who it is when stalled waiting for input
    const bool showNet = ctx.settings.values().gameplay.showNetwork && !session.isOffline();
    u32 hostPlayer = 0; // not always the first: another player takes over when the host leaves
    for (const session::LobbyMember& member : session.lobbyMembers())
        if (member.host) hostPlayer = member.player;
    for (u32 i = 0; i < m_hudVm.playersCount; ++i) {
        PlayerRowVm& row = m_hudVm.players[i];
        row.ping = session.pingMs(i);
        row.pingBad = showNet && i != hostPlayer && row.ping >= look.badPingMs;
        row.pingGood = showNet && i != hostPlayer && !row.pingBad;
    }
    m_hudVm.waiting.clear();
    if (const u32 mask = showNet ? session.waitingFor() : 0u) {
        std::string list;
        for (u32 i = 0; i < m_hudVm.playersCount; ++i)
            if (mask & (1u << i)) list += (list.empty() ? "" : ", ") + names[i];
        m_hudVm.waiting = ctx.strings.format("hud.waiting", {{"names", list}});
    }
    m_hudVm.totalFalls = m_save.falls;
    m_hudVm.playMinutes = static_cast<u32>(m_save.playSeconds / 60.0f);
    for (const ui::Action& a : ctx.ui.actions())
        if (kDevBuild && a.name == "debug.shockwave") sim::sendCommand(session, DebugShockwave{});
}

void GameSession::buildFrame(game::GameContext& ctx, f64 now, render::FrameParams& frame, render::DrawList& out) {
    const u8 localPlayer = ctx.session.localPlayer();
    const bool started = sim().started();
    const ViewTuning& look = ctx.viewTuning<ViewTuning>();
    if (!started) { // behind the menu/lobby: slowly circles and shows the arena
        camera::Brain& menu = m_menuCamera.brain;
        menu.setFallback(look.camera.menu);
        camera::BrainInput in;
        in.dt = static_cast<f32>(std::clamp(now - m_menuTime, 0.0, 0.1));
        in.defaultFov = ctx.settings.values().display.fov;
        m_menuTime = now;
        menu.update(in);
        menu.apply(ctx.viewport, look.camera.nearPlane, look.camera.farPlane, frame);
        applyEnvironment(m_scene.environment, ctx.models, frame);
        applyProbes(m_sceneDraw.undrawn(), ctx.models, m_probes, frame);
        applyLights(m_sceneDraw.undrawn(), m_view, m_viewTime, m_lights, frame);
        m_view.deforms.begin(m_viewTime, asset::windVelocity(frame.windDirection, frame.windStrength));
        m_sceneDraw.draw(ctx.models, frame, m_viewTime, out, {.deforms = &m_view.deforms});
        return;
    }
    // When hitstop starts, hold the image of that moment, and return to the current state when it ends
    const bool hitStop = ctx.feedback.hitStop();
    if (hitStop && !m_frozen) {
        m_frozenPrevious = sim().previous();
        m_frozenCurrent = sim().world().state;
        m_frozenAlpha = sim().alpha();
    }
    m_frozen = hitStop;
    const WorldState& previous = m_frozen ? m_frozenPrevious : sim().previous();
    const WorldState& current = m_frozen ? m_frozenCurrent : sim().world().state;
    const f32 alpha = m_frozen ? m_frozenAlpha : sim().alpha();

    // The camera follows the Pawn I possess. While waiting to respawn it stays at the last spot (spectating).
    const Pawn* mine = nullptr;
    Vec3 target;
    if (localPlayer < current.playerCount) {
        const Controller* c = current.controllers.get(current.slots[localPlayer].controller);
        mine = c ? current.pawns.get(c->pawn) : nullptr;
        if (mine) {
            const Pawn* before = previous.pawns.get(c->pawn);
            target = lerp(before ? before->position : mine->position, mine->position, alpha) + m_prediction.offset;
        }
    }
    const f32 dt = static_cast<f32>(std::clamp(now - m_cameraTime, 0.0, 0.1)); // first frame / stalls: no jumps
    m_cameraTime = now;
    m_cameraEvents.clear();
    const Vec3 shake = ctx.feedback.cameraShake(mine ? target : m_camera.brain.pose().position); // impulses come from the feedback table
    m_camera.update(sim().world(), mine, mine ? &target : nullptr, hitStop ? 0.0f : dt, ctx.settings.values().display.fov, shake,
                    m_cameraEvents);
    m_camera.apply(ctx.viewport, look.camera, frame);
    for (const std::string& row : m_cameraEvents) ctx.feedback.play(row, frame.cameraPos); // cutscene events
    applyEnvironment(m_scene.environment, ctx.models, frame);
    applyProbes(m_sceneDraw.undrawn(), ctx.models, m_probes, frame);
    applyLights(m_sceneDraw.undrawn(), m_view, m_viewTime, m_lights, frame);

    // A solid a joint made dynamic is drawn where the physics has it (the current tick, not interpolated)
    m_movedSolids.clear();
    for (const World::LinkedSolid& l : sim().world().linkedSolids)
        m_movedSolids.push_back({l.entity, sim().world().physics.position(l.body), sim().world().physics.rotation(l.body)});
    m_view.deforms.begin(m_viewTime, asset::windVelocity(frame.windDirection, frame.windStrength));
    m_sceneDraw.draw(ctx.models, frame, m_viewTime, out, {.ownedByGame = false, .moved = &m_movedSolids, .deforms = &m_view.deforms});
    drawPlatforms(m_scene, sim().world(), previous, current, alpha, ctx.models, m_view, out);
    drawBreakables(sim().world(), previous, current, alpha, ctx.models, m_view, out);
    m_view.animEvents.clear();
    drawWorld(previous, current, alpha, localPlayer, now, m_viewTime, look, sim().world().tuning.car, ctx.models, m_view, out, m_prediction.offset);
    for (const WorldView::AnimEvent& e : m_view.animEvents) { // footsteps etc. (feedback table rows)
        if (e.row == "Footstep" && m_water.footstep(e.position, m_viewTime)) continue;
        ctx.feedback.play(e.row, e.position);
    }
    m_water.apply(m_viewTime, look.water, frame, out);
    // Name tags above characters (world-space UI): above the interpolated position
    for (u32 slot = 0; slot < current.playerCount && slot < m_tagVms.size(); ++slot) {
        const Pawn* pawn = playerPawn(current, slot);
        if (!pawn) continue;
        const Controller* c = current.controllers.get(current.slots[slot].controller);
        const Pawn* before = c ? previous.pawns.get(c->pawn) : nullptr;
        const Vec3 at = lerp(before ? before->position : pawn->position, pawn->position, alpha) +
                        (slot == localPlayer ? m_prediction.offset : Vec3{});
        NameTagVm& tag = m_tagVms[slot];
        tag.name = screens::Flow::playerName(ctx.session, slot);
        tag.you = slot == localPlayer;
        tag.color = look.playerColors[slot];
        const f32 health = playerValue(current, slot, "healthRatio", -1.0f); // no system gives it: no bar
        tag.hasHealth = health >= 0.0f;
        tag.healthRatio = tag.hasHealth ? health : 1.0f;
        ctx.ui.drawAt(m_nameTag, at + Vec3{0.0f, look.nameTagHeight, 0.0f}, tag);
    }
    m_effects.draw(m_viewTime, look.shockwave, ctx.models.boxMesh(), out);
}

// Debug window (F1 in dev builds, during editor play). Buttons that change the simulation send confirmed commands.
void GameSession::debugUi(game::GameContext& ctx) {
#if MEALKIT_DEBUG_UI
    if (!sim().started()) return;
    const World& world = sim().world();
    const WorldState& state = world.state;
    ImGui::SetNextWindowPos(ImVec2(ctx.viewport.x + 10.0f, ctx.viewport.y + 10.0f), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Sandbox", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("tick %u | player %u of %u | phase %u", state.tick, ctx.session.localPlayer() + 1, state.playerCount,
                    static_cast<u32>(matchFlow(state).phase));
        ImGui::Text("pawns %u | boxes %u | moving bodies %u", state.pawns.count(), state.props.count(), world.activeBodies());
        for (u32 i = 0; i < state.playerCount; ++i) ImGui::Text("P%u falls %u", i + 1, state.slots[i].falls);
        if (ImGui::Button("Shockwave (F8)")) sim::sendCommand(ctx.session, DebugShockwave{});
        ImGui::SameLine();
        ImGui::TextDisabled("sent as a command");
    }
    ImGui::End();
#else
    (void)ctx;
#endif
}

} // namespace sandbox
