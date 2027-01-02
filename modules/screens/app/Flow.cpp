// Vendored copy of module-screens 0.6.0; change it in that repo (tools\module.ps1 update), not here.
#include "screens/app/Flow.h"

#include "mealkit/core/Version.h"
#include "mealkit/game/Loadout.h"
#include "mealkit/game/MatchService.h"
#if __has_include("mealkit/game/Moderation.h")
#include "mealkit/game/Moderation.h"
#endif
#include "mealkit/input/Actions.h"
#include "mealkit/loc/Strings.h"
#include "mealkit/platform/Paths.h"
#include "mealkit/platform/Window.h"
#include "mealkit/settings/Settings.h"

#include <algorithm>
#include <array>
#include <utility>
#include <vector>

using namespace mealkit;

namespace screens {
namespace {

// Screen layers (higher ones receive input first). The engine opens the settings screen above these
constexpr i32 kMenuLayer = 10;
constexpr i32 kResultsLayer = 15;
constexpr i32 kPauseLayer = 20;
constexpr i32 kPlayersLayer = 25; // over the lobby or the pause menu

// The game's own copy (assets/ui/<name>.ui) when it has one, else the module's
std::string screenFile(const char* name) {
    const std::string own = std::string("ui/") + name + ".ui";
    return findAssetFile(own).empty() ? "modules/screens/" + own : own;
}

// Several players on this PC, in engines that have them (templates: an older engine's classes lack the members)
template <class Session>
bool onThisPc(const Session& session, u32 player) {
    if constexpr (requires { session.isLocalPlayer(player); }) return session.isLocalPlayer(player);
    else return player == session.localPlayer();
}
template <class Match>
u32 localPlayers(const Match& match) {
    if constexpr (requires { match.localPlayers(); }) return match.localPlayers();
    else return 1;
}
template <class Match>
void setLocalPlayers(Match& match, u32 count) {
    if constexpr (requires { match.setLocalPlayers(count); }) match.setLocalPlayers(count);
}
template <class Context>
bool anyonePressed(const Context& ctx, const char* action) {
    bool pressed = ctx.actions.pressed(action);
    if constexpr (requires { ctx.actionsOf(1u); })
        for (u32 i = 1; i < ctx.session.localPlayerCount(); ++i) pressed = pressed || ctx.actionsOf(i).pressed(action);
    return pressed;
}

// Chat, names and people who misbehave, in engines that have game::Moderation (0.9.75). In an older one everything is shown as written
template <class Context>
std::string shown(const Context& ctx, const std::string& written) {
    if constexpr (requires { ctx.moderation; }) return ctx.moderation.text(written);
    else return written;
}
template <class Context, class Who>
bool isBlocked(const Context& ctx, const Who& who) {
    if constexpr (requires { ctx.moderation; }) return ctx.moderation.blocked(who);
    else return false;
}
template <class Context>
void block(Context& ctx, u32 player, bool on) {
    if constexpr (requires { ctx.moderation; }) ctx.moderation.setBlocked(ctx.session, player, on);
}
// The string key of what became of the report
const char* report([[maybe_unused]] game::GameContext& ctx, [[maybe_unused]] u32 player, [[maybe_unused]] u32 reason) {
#if __has_include("mealkit/game/Moderation.h")
    switch (ctx.moderation.report(ctx.match, player, static_cast<game::ReportReason>(reason))) {
    case game::ReportResult::Sent: return "players.sent";
    case game::ReportResult::Saved: return "players.saved";
    case game::ReportResult::Again: return "players.again";
    case game::ReportResult::None: break;
    }
#endif
    return "players.failed";
}
// Room codes, in engines whose match service has them for every kind of room (0.9.119)
template <class Match>
u64 roomCode(const Match& match) {
    if constexpr (requires { match.roomCode(); }) return match.roomCode();
    else return 0;
}
template <class Match>
bool joinsByCode(const Match& match) {
    if constexpr (requires { match.joinsByCode(); }) return match.joinsByCode();
    else return false;
}
template <class Match>
bool hasInviteWindow(const Match& match) {
    if constexpr (requires { match.hasInviteWindow(); }) return match.hasInviteWindow();
    else return match.usesOnline();
}
// A room that couldn't be opened or entered: the title and the text of the message, by string key. nullptr = something else ended
template <class Match>
const char* openFailureKey([[maybe_unused]] const Match& match, [[maybe_unused]] bool title) {
    if constexpr (requires { match.openFailure(); }) {
        using Failure = decltype(match.openFailure());
        if (match.openFailure() == Failure::Host) return title ? "message.noHostTitle" : "message.noHost";
        if (match.openFailure() == Failure::Join) return title ? "message.rejected" : "message.noRoom";
    }
    return nullptr;
}
// For the screen reader, when it is on
template <class Context>
void say(Context& ctx, const std::string& text) {
    if constexpr (requires { ctx.ui.say(text); }) ctx.ui.say(text);
}

} // namespace

std::string Flow::playerName(const game::GameContext& ctx, u32 slot) { return shown(ctx, playerName(ctx.session, slot)); }

std::string Flow::playerName(const session::Session& session, u32 slot) {
    for (const session::LobbyMember& m : session.lobbyMembers())
        if (m.player == slot && !m.name.empty()) return m.name;
    return "P" + std::to_string(slot + 1);
}

bool Flow::blocksInput() const { return m_screen != Screen::Match || m_paused || m_chatOpen || m_ids.results != 0; }
bool Flow::pausesSimulation() const { return m_paused && m_pause.offline; }

bool Flow::takeSaveChanged() {
    const bool changed = m_saveChanged;
    m_saveChanged = false;
    return changed;
}

void Flow::closeAll(game::GameContext& ctx) {
    for (ui::ScreenId* id : {&m_ids.title, &m_ids.menu, &m_ids.join, &m_ids.lobby, &m_ids.loading, &m_ids.message,
                             &m_ids.pause, &m_ids.results, &m_ids.players}) {
        if (*id) ctx.ui.close(*id);
        *id = 0;
    }
    m_paused = m_chatOpen = m_chatFocusPending = false;
}

void Flow::show(game::GameContext& ctx, Screen screen) {
    closeAll(ctx);
    m_screen = screen;
    ctx.match.setBrowsing(screen == Screen::Join); // LAN room search only while on the join screen
    switch (screen) {
    case Screen::Title:
        m_ids.title = ctx.ui.open(screenFile("title"), kMenuLayer);
        ctx.ui.bind(m_ids.title, m_title);
        break;
    case Screen::Menu:
        m_ids.menu = ctx.ui.open(screenFile("menu"), kMenuLayer);
        ctx.ui.bind(m_ids.menu, m_menu);
        break;
    case Screen::Join:
        m_join.error.clear();
        m_ids.join = ctx.ui.open(screenFile("join"), kMenuLayer);
        ctx.ui.bind(m_ids.join, m_join);
        break;
    case Screen::Lobby:
        m_lobby.ready = ctx.session.localReady();
        m_lobby.chatDraft.clear();
        m_known.clear();
        m_lobby.localPlayers = localPlayers(ctx.match) - 1;
        m_ids.lobby = ctx.ui.open(screenFile("lobby"), kMenuLayer);
        ctx.ui.bind(m_ids.lobby, m_lobby);
        break;
    case Screen::Loading: m_ids.loading = ctx.ui.open(screenFile("loading"), kMenuLayer); break;
    case Screen::Message:
        m_ids.message = ctx.ui.open(screenFile("message"), kMenuLayer);
        ctx.ui.bind(m_ids.message, m_message);
        break;
    case Screen::Match:
    case Screen::None: break; // the HUD is opened by GameSession when the match starts
    }
}

void Flow::stop(game::GameContext& ctx) {
    for (ui::ScreenId* id : {&m_ids.pause, &m_ids.results, &m_ids.players}) {
        if (*id) ctx.ui.close(*id);
        *id = 0;
    }
    m_paused = m_chatOpen = false;
}

void Flow::update(game::GameContext& ctx, const FlowGame& game, FlowSave save, FlowChat chat, f64 dt) {
    m_time += dt;
    session::Session& session = ctx.session;
    if (!m_nameLoaded) { // first time: the name from the save (or the engine's default name: account/user name)
        m_nameLoaded = true;
        if (save.playerName && !save.playerName->empty()) session.setLocalName(*save.playerName);
        m_menu.playerName = session.localName();
        const game::BuildInfo& build = ctx.match.config().build;
        m_version = build.gameVersion[0] ? std::string("v") + build.gameVersion + " (" + build.commit + ")" : std::string();
        m_title.version = (m_version.empty() ? std::string() : m_version + "  ·  ") + "MealKit " + MEALKIT_VERSION;
    }

    // Screen to show now: decided by the session phase (if there's no session, the screen chosen on the menu side)
    Screen target = m_menuScreen;
    switch (ctx.match.phase()) {
    case game::MatchPhase::Menu: target = m_menuScreen; break;
    case game::MatchPhase::Opening:
    case game::MatchPhase::Connecting:
    case game::MatchPhase::Lobby: target = Screen::Lobby; break;
    case game::MatchPhase::Running: target = game.inMatch ? Screen::Match : Screen::Loading; break;
    case game::MatchPhase::Ended: target = Screen::Message; break;
    }
    if (target != m_screen) show(ctx, target);

    switch (m_screen) {
    case Screen::Title: {
        bool next = ctx.actions.pressed("ui.confirm");
        for (const ui::Action& a : ctx.ui.actions()) next = next || a.name == "title.start";
        if (next) {
            m_menuScreen = Screen::Menu;
            show(ctx, Screen::Menu);
        }
        break;
    }
    case Screen::Menu: updateMenu(ctx, save); break;
    case Screen::Join: updateJoin(ctx); break;
    case Screen::Lobby: updateLobby(ctx, game, save); break;
    case Screen::Match:
        if (game.inMatch) updateMatch(ctx, game, chat);
        break;
    case Screen::Message:
        m_message.text = endText(ctx);
        if (const char* key = openFailureKey(ctx.match, true)) m_message.title = ctx.strings.get(key);
        else m_message.title = ctx.strings.get(ctx.session.rejectInfo().reason != session::RejectReason::None ? "message.rejected" : "message.title");
        for (const ui::Action& a : ctx.ui.actions())
            if (a.name == "message.ok") {
                ctx.match.leave();
                m_menuScreen = Screen::Menu;
            }
        break;
    case Screen::Loading:
    case Screen::None: break;
    }
}

// Disconnect reason: for connection rejections, what differs (version, platform, game data), otherwise the session's reason
std::string Flow::endText(game::GameContext& ctx) const {
    if (const char* key = openFailureKey(ctx.match, false)) return ctx.strings.get(key);
    const session::RejectInfo& r = ctx.session.rejectInfo();
    switch (r.reason) {
    case session::RejectReason::Version:
        return ctx.strings.format("reject.version", {{"mine", ctx.match.config().build.gameVersion}, {"host", r.hostVersion}});
    case session::RejectReason::Platform: return ctx.strings.format("reject.platform", {{"host", r.hostGroup}});
    case session::RejectReason::Content: {
        static const char* keys[] = {"content.scene", "content.models", "content.tuning", "content.project", "content.tables",
                                     "content.simFiles"};
        std::string parts;
        for (u32 i = 0; i < 6; ++i)
            if (r.contentMask & (1u << i)) parts += (parts.empty() ? "" : ", ") + ctx.strings.get(keys[i]);
        return ctx.strings.format("reject.content", {{"parts", parts}});
    }
    case session::RejectReason::Full: return ctx.strings.get("reject.full");
    case session::RejectReason::InProgress: return ctx.strings.get("reject.started");
    case session::RejectReason::Input: {
        static constexpr const char* kInputKeys[] = {"lobby.inputKeyboard", "lobby.inputGamepad", "lobby.inputTouch"};
        return ctx.strings.format("reject.input", {{"host", ctx.strings.get(kInputKeys[static_cast<u32>(r.hostInput)])}});
    }
    case session::RejectReason::Crossplay: return ctx.strings.format("reject.crossplay", {{"host", r.hostPlatform}});
    case session::RejectReason::Kicked: return ctx.strings.get("reject.kicked");
    case session::RejectReason::None: break;
    }
    return ctx.match.error();
}

void Flow::updateMenu(game::GameContext& ctx, FlowSave save) {
    m_menu.onlineAvailable = ctx.match.onlineAvailable();
    // Name: after typing finishes (when text input ends), into the session and the save
    if (!ctx.ui.editingText() && m_menu.playerName != ctx.session.localName()) {
        ctx.session.setLocalName(m_menu.playerName);
        m_menu.playerName = ctx.session.localName(); // cut by the length limit
        if (save.playerName) {
            *save.playerName = m_menu.playerName;
            m_saveChanged = true;
        }
    }
    for (const ui::Action& a : ctx.ui.actions()) {
        bool ok = true;
        if (a.name == "menu.solo") ok = ctx.match.playOffline();
        else if (a.name == "menu.host") ok = ctx.match.host();
        else if (a.name == "menu.online") ok = ctx.match.hostOnline();
        else if (a.name == "menu.join") {
            m_menuScreen = Screen::Join;
            show(ctx, Screen::Join);
            return;
        } else if (a.name == "menu.quit") ctx.match.quit(); // the exe closes its window, editor play stops
        else if (a.name == "menu.back") {
            m_menuScreen = Screen::Title;
            show(ctx, Screen::Title);
            return;
        }
        m_menu.error = ok ? std::string() : ctx.match.error();
    }
}

void Flow::updateJoin(game::GameContext& ctx) {
    const std::vector<game::RoomEntry>& rooms = ctx.match.rooms();
    m_join.roomsCount = std::min<u32>(static_cast<u32>(rooms.size()), 12);
    for (u32 i = 0; i < m_join.roomsCount; ++i) {
        RoomRowVm& row = m_join.rooms[i];
        row.hostName = shown(ctx, rooms[i].hostName);
        row.players = std::to_string(rooms[i].players) + "/" + std::to_string(rooms[i].maxPlayers);
        row.address = rooms[i].address;
        row.compatible = rooms[i].compatible;
        row.note = rooms[i].compatible ? std::string()
                   : rooms[i].sameBuild   ? ctx.strings.get("join.otherData")
                                          : ctx.strings.format("join.otherVersion", {{"version", rooms[i].version}});
    }
    m_join.noRooms = m_join.roomsCount == 0;
    m_join.codes = joinsByCode(ctx.match);
    for (const ui::Action& a : ctx.ui.actions()) {
        if (a.name == "join.back") {
            m_menuScreen = Screen::Menu;
            show(ctx, Screen::Menu);
            return;
        }
        std::string address;
        if (a.name == "join.room" && a.listIndex >= 0 && static_cast<u32>(a.listIndex) < m_join.roomsCount)
            address = m_join.rooms[a.listIndex].address;
        if (a.name == "join.address") address = m_join.address;
        if (address.empty()) continue;
        m_join.error = ctx.match.join(address) ? std::string() : ctx.match.error();
    }
}

void Flow::updateLobby(game::GameContext& ctx, const FlowGame& game, FlowSave save) {
    session::Session& session = ctx.session;
    const game::MatchPhase phase = ctx.match.phase();
    m_lobby.connecting = phase != game::MatchPhase::Lobby;
    m_lobby.isHost = session.isHost() && !m_lobby.connecting;
    m_lobby.offline = session.isOffline();
    m_lobby.online = ctx.match.usesOnline();
    m_lobby.canInvite = m_lobby.online && hasInviteWindow(ctx.match);
    const std::string code = m_lobby.connecting || !roomCode(ctx.match) ? std::string() : std::to_string(roomCode(ctx.match));
    m_lobby.roomCode = code.size() == 6 ? code.substr(0, 3) + " " + code.substr(3) : code; // easier to read out; join takes the space too
    m_lobby.codeCopied = m_time < m_codeCopiedUntil;
    m_lobby.title = ctx.strings.get(m_lobby.offline ? "lobby.solo"
                                    : m_lobby.online ? "lobby.online"
                                    : m_lobby.isHost ? "lobby.hosting"
                                                     : "lobby.joined");
    if (m_lobby.connecting) m_lobby.title = ctx.strings.get("lobby.connecting");

    // My ready/choice (the choice stays in the save and becomes the next match's loadout: the game reads it into its loadout)
    session.setLocalReady(m_lobby.ready);
    const u32 choices = static_cast<u32>(game.choices.size());
    m_lobby.hasChoice = choices > 0;
    if (save.lobbyChoice) m_choice = *save.lobbyChoice;
    if (choices > 0 && m_lobby.choice != m_choice) {
        m_choice = std::min<u32>(m_lobby.choice, choices - 1);
        if (save.lobbyChoice) {
            *save.lobbyChoice = m_choice;
            m_saveChanged = true;
        }
    }
    m_lobby.choice = m_choice;

    // Players on this PC: the room may be full, so the screen shows what it came to
    const u32 most = std::min<u32>(game.localPlayers, 4);
    m_lobby.hasLocalPlayers = most > 1 && !m_lobby.connecting;
    if (!m_lobby.connecting && m_lobby.localPlayers + 1 != localPlayers(ctx.match) && m_lobby.localPlayers < std::max(most, 1u))
        setLocalPlayers(ctx.match, m_lobby.localPlayers + 1);
    m_lobby.localPlayers = localPlayers(ctx.match) - 1;
    m_lobby.needPads = m_lobby.localPlayers > 0;

    const std::vector<session::LobbyMember>& members = session.lobbyMembers();
    m_lobby.playersCount = std::min<u32>(static_cast<u32>(members.size()), session::kMaxPlayers);
    bool allReady = true;
    for (u32 i = 0; i < m_lobby.playersCount; ++i) {
        const session::LobbyMember& m = members[i];
        LobbyRowVm& row = m_lobby.players[i];
        row.name = shown(ctx, m.name);
        row.ready = m.ready;
        row.host = m.host;
        row.you = onThisPc(session, m.player);
        row.color = game.playerColors.empty() ? Color{} : game.playerColors[i % game.playerColors.size()];
        row.choice.clear();
        if (choices > 0 && game.memberChoice) row.choice = ctx.strings.get(game.choices[std::min(game.memberChoice(m), choices - 1)]);
        row.ping = m.host || !ctx.settings.values().gameplay.showNetwork
                       ? std::string()
                       : ctx.strings.format("hud.ping", {{"ping", std::to_string(m.pingMs)}});
        static constexpr const char* kInputKeys[] = {"lobby.inputKeyboard", "lobby.inputGamepad", "lobby.inputTouch"};
        row.input = m_lobby.offline ? std::string() : ctx.strings.get(kInputKeys[static_cast<u32>(m.input)]);
        if (!m.host && !m.ready) allReady = false;
    }
    m_lobby.canStart = m_lobby.isHost && allReady;
    m_lobby.waiting = !m_lobby.isHost && !m_lobby.connecting;
    m_lobby.needReady = m_lobby.isHost && !m_lobby.offline && !allReady;
    m_lobby.version = m_version;
    m_lobby.slowWarning.clear();
    if (const u32 slow = ctx.match.slowPlayers()) { // people farther than the input delay cap (mealkit.project)
        std::string names;
        for (const session::LobbyMember& m : members)
            if (m.player < 32 && (slow & (1u << m.player))) names += (names.empty() ? "" : ", ") + shown(ctx, m.name);
        m_lobby.slowWarning = ctx.strings.format("lobby.slow", {{"names", names}});
    }
    fillChat(ctx, m_lobby.chat.data(), m_lobby.chatCount, 8);
    sayNews(ctx);
    m_lobby.hasOthers = hasOthers(session);
    updatePlayers(ctx);

    for (const ui::Action& a : ctx.ui.actions()) {
        if (a.name == "lobby.start" && m_lobby.canStart) ctx.match.start();
        else if (a.name == "lobby.leave") {
            ctx.match.leave();
            m_menuScreen = Screen::Menu;
        } else if (a.name == "lobby.invite") ctx.match.inviteFriends();
        else if (a.name == "lobby.copyCode" && !code.empty()) {
            setClipboardText(code);
            m_codeCopiedUntil = m_time + 2.0;
        }
        else if (a.name == "chat.send") {
            session.sendChat(m_lobby.chatDraft);
            m_lobby.chatDraft.clear();
        }
    }
}

// The last lines, without those of people I blocked
void Flow::fillChat(const game::GameContext& ctx, ChatLineVm* lines, u32& count, u32 capacity) {
    const std::vector<session::ChatMessage>& log = ctx.session.chatLog();
    std::vector<const session::ChatMessage*> last;
    for (size_t i = log.size(); i-- > 0 && last.size() < capacity;)
        if (!isBlocked(ctx, log[i])) last.push_back(&log[i]);
    count = static_cast<u32>(last.size());
    for (u32 i = 0; i < count; ++i) {
        lines[i].name = shown(ctx, last[count - 1 - i]->name);
        lines[i].text = shown(ctx, last[count - 1 - i]->text);
    }
}

bool Flow::hasOthers(const session::Session& session) {
    return !session.isOffline() && std::any_of(session.lobbyMembers().begin(), session.lobbyMembers().end(), [&](const session::LobbyMember& m) { return !onThisPc(session, m.player); });
}

// For the screen reader: who came and went, and what others write. Returns whether there is a new line to show
bool Flow::sayNews(game::GameContext& ctx) {
    std::vector<std::pair<u32, std::string>> here;
    if (!ctx.session.isOffline())
        for (const session::LobbyMember& m : ctx.session.lobbyMembers())
            if (!onThisPc(ctx.session, m.player)) here.emplace_back(m.player, m.name);
    if (m_screen == Screen::Lobby) {
        const auto missing = [](const auto& list, const std::string& name) { return std::none_of(list.begin(), list.end(), [&](const auto& e) { return e.second == name; }); };
        for (const auto& [player, name] : here)
            if (missing(m_known, name)) say(ctx, ctx.strings.format("say.joined", {{"name", shown(ctx, name)}}));
        for (const auto& [player, name] : m_known)
            if (missing(here, name)) say(ctx, ctx.strings.format("say.left", {{"name", shown(ctx, name)}}));
        m_known = std::move(here);
    }
    const std::vector<session::ChatMessage>& log = ctx.session.chatLog();
    if (log.empty() || log.back().serial == m_lastChatSerial) return false;
    if (log.back().serial < m_lastChatSerial) m_lastChatSerial = 0; // another session
    bool news = false;
    for (const session::ChatMessage& line : log) {
        if (line.serial <= m_lastChatSerial || isBlocked(ctx, line)) continue;
        news = true;
        if (!onThisPc(ctx.session, line.player)) say(ctx, ctx.strings.format("say.chat", {{"name", shown(ctx, line.name)}, {"text", shown(ctx, line.text)}}));
    }
    m_lastChatSerial = log.back().serial;
    return news;
}

// The players screen (players.open in the lobby and the pause menu): block, report, remove
void Flow::updatePlayers(game::GameContext& ctx) {
    session::Session& session = ctx.session;
    if (!m_ids.players) {
        for (const ui::Action& a : ctx.ui.actions())
            if (a.name == "players.open" && !m_ids.players) {
                m_players = {};
                m_ids.players = ctx.ui.open(screenFile("players"), kPlayersLayer);
                ctx.ui.bind(m_ids.players, m_players);
            }
        if (!m_ids.players) return;
    }
    const std::vector<session::LobbyMember>& members = session.lobbyMembers();
    const auto fill = [&] {
        m_players.playersCount = 0;
        for (const session::LobbyMember& m : members) {
            if (onThisPc(session, m.player) || m_players.playersCount >= m_players.players.size()) continue;
            m_playerOf[m_players.playersCount] = m.player;
            PlayersRowVm& row = m_players.players[m_players.playersCount++];
            row.name = shown(ctx, m.name);
            row.blocked = isBlocked(ctx, m);
            row.removable = session.isHost();
        }
        m_players.nobody = m_players.playersCount == 0;
    };
    const auto ask = [&](u32 row, bool removing) {
        m_askedPlayer = m_playerOf[row];
        m_askedName = playerName(session, m_askedPlayer);
        m_players.asking = true;
        m_players.removing = removing;
        m_players.reasonsCount = 0;
        m_players.question = ctx.strings.format(removing ? "players.removeAsk" : "players.reportAsk", {{"name", m_players.players[row].name}});
        if (removing) return;
        for (const char* key : {"harassment", "cheating", "name", "spam", "other"}) // order of game::ReportReason
            m_players.reasons[m_players.reasonsCount++].text = ctx.strings.get(std::string("players.reason.") + key);
    };
    const auto tell = [&](const char* key, const std::string& name) {
        m_players.result = ctx.strings.format(key, {{"name", shown(ctx, name)}, {"folder", ctx.userFolder + "/reports"}});
    };
    for (const ui::Action& a : ctx.ui.actions()) {
        if (a.screen != m_ids.players) continue;
        const bool onRow = a.listIndex >= 0 && static_cast<u32>(a.listIndex) < m_players.playersCount;
        const u32 row = onRow ? static_cast<u32>(a.listIndex) : 0;
        // The one the question is about may have left meanwhile, and somebody else taken the place
        const bool there = m_players.asking && playerName(session, m_askedPlayer) == m_askedName;
        if (a.name == "players.block" && onRow) {
            const std::string name = playerName(session, m_playerOf[row]);
            const bool on = !m_players.players[row].blocked;
            block(ctx, m_playerOf[row], on);
            tell(on ? "players.blocked" : "players.unblocked", name);
        } else if (a.name == "players.report" && onRow) {
            ask(row, false);
        } else if (a.name == "players.remove" && onRow && session.isHost()) {
            ask(row, true);
        } else if (a.name == "players.reason" && a.listIndex >= 0) {
            tell(there ? report(ctx, m_askedPlayer, static_cast<u32>(a.listIndex)) : "players.failed", m_askedName);
            m_players.asking = false;
        } else if (a.name == "players.yes") {
            if (there && session.kickPlayer(m_askedPlayer)) tell("players.removed", m_askedName);
            m_players.asking = false;
        } else if (a.name == "players.cancel" || (a.name == "players.close" && m_players.asking)) {
            m_players.asking = false;
        } else if (a.name == "players.close") {
            ctx.ui.close(m_ids.players);
            m_ids.players = 0;
            return;
        }
    }
    fill(); // after the actions: they name rows as they were shown
}

void Flow::fillResults(game::GameContext& ctx, const FlowGame& game) {
    std::array<u32, session::kMaxPlayers> order{};
    const u32 count = std::min<u32>(game.playerCount, session::kMaxPlayers);
    for (u32 i = 0; i < count; ++i) order[i] = i;
    // Best score first (player index order on ties)
    std::stable_sort(order.begin(), order.begin() + count, [&](u32 a, u32 b) {
        return game.lowestFirst ? game.score[a] < game.score[b] : game.score[a] > game.score[b];
    });
    m_results.rowsCount = count;
    for (u32 i = 0; i < count; ++i) {
        const u32 slot = order[i];
        ResultRowVm& row = m_results.rows[i];
        row.rank = i > 0 && game.score[slot] == game.score[order[i - 1]] ? m_results.rows[i - 1].rank : i + 1;
        row.name = playerName(ctx, slot);
        row.score = game.score[slot];
        row.you = onThisPc(ctx.session, slot);
        row.winner = row.rank == 1;
        row.color = game.playerColors.empty() ? Color{} : game.playerColors[slot % game.playerColors.size()];
    }
    m_results.isHost = ctx.session.isHost();
    const f64 left = std::max(0.0, static_cast<f64>(game.resultsSeconds) - (m_time - m_resultsTime));
    m_results.secondsLeft = static_cast<u32>(left + 0.999);
    if (m_results.isHost && left <= 0.0) ctx.match.returnToLobby(); // host: everyone back to the lobby shortly
}

void Flow::updateMatch(game::GameContext& ctx, const FlowGame& game, FlowChat chat) {
    session::Session& session = ctx.session;

    // Results: when the simulation says it's over (on the same tick for everyone)
    if (game.results && !m_ids.results) {
        for (ui::ScreenId* id : {&m_ids.pause, &m_ids.players}) {
            if (*id) ctx.ui.close(*id);
            *id = 0;
        }
        m_paused = m_chatOpen = false;
        m_resultsTime = m_time;
        m_ids.results = ctx.ui.open(screenFile("results"), kResultsLayer);
        ctx.ui.bind(m_ids.results, m_results);
    }
    if (m_ids.results) fillResults(ctx, game);

    // Pause: Esc (menu.pause). When open, the screen's back (ui.back) closes it
    const bool pauseWasOpen = m_paused;
    if (!pauseWasOpen && !m_ids.results && !m_chatOpen && !ctx.settings.isOpen() && anyonePressed(ctx, "menu.pause")) {
        m_paused = true;
        m_pause.offline = session.isOffline();
        m_pause.isHost = session.isHost() && !session.isOffline();
        m_ids.pause = ctx.ui.open(screenFile("pause"), kPauseLayer);
        ctx.ui.bind(m_ids.pause, m_pause);
    }

    // Chat (multiplayer): Enter opens the HUD input field, Enter sends. Esc just closes it
    const bool hasChat = chat.lines && chat.count && chat.open && chat.draft;
    if (hasChat && !session.isOffline() && !m_chatOpen && !m_paused && !m_ids.results && ctx.actions.pressed("chat.open")) {
        m_chatOpen = m_chatFocusPending = true; // starts typing on the frame after the input field appears
        chat.draft->clear();
    } else if (m_chatOpen && m_chatFocusPending) {
        if (ctx.ui.focusText(chat.screen, "chatInput")) m_chatFocusPending = false;
    } else if (m_chatOpen && !ctx.ui.editingText()) {
        m_chatOpen = false;
    }
    if (sayNews(ctx)) m_chatShownUntil = m_time + game.chatShowSeconds;
    if (hasChat) {
        fillChat(ctx, chat.lines, *chat.count, chat.capacity);
        if (!m_chatOpen && m_time > m_chatShownUntil) *chat.count = 0;
        *chat.open = m_chatOpen;
    }
    if (m_paused) {
        m_pause.hasOthers = hasOthers(session);
        updatePlayers(ctx);
    }

    for (const ui::Action& a : ctx.ui.actions()) {
        if (a.name == "chat.send" && hasChat) {
            session.sendChat(*chat.draft);
            chat.draft->clear();
            m_chatOpen = false;
        } else if (a.name == "pause.resume" && m_paused) {
            ctx.ui.close(m_ids.pause);
            m_ids.pause = 0;
            m_paused = false;
        } else if (a.name == "pause.lobby" || a.name == "results.lobby") {
            ctx.match.returnToLobby();
        } else if (a.name == "pause.leave" || a.name == "results.leave") {
            ctx.match.leave();
            m_menuScreen = Screen::Menu;
        }
    }
}

} // namespace screens
