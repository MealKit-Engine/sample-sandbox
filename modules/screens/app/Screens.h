// Vendored copy of module-screens 0.6.0; change it in that repo (tools\module.ps1 update), not here.
#pragma once

#include "mealkit/core/Reflect.h"
#include "mealkit/session/Session.h"
#include "screens/view/Chat.h"

#include <string>

// View models of the screen flow (title → menu → join → lobby → loading → match (pause, results) → lobby).
// The module's .ui files (modules/screens/ui/) bind by field name; which screen to open and button handling are in app/Flow.cpp.
// Screens only read these values; only input widgets (name, address, chat, ready, choice) write their own fields.
namespace screens {

MEALKIT_VIEWMODEL(TitleVm) {
    MEALKIT_FIELD(std::string, version, {}, "Game and engine version");
};

MEALKIT_VIEWMODEL(MenuVm) {
    MEALKIT_FIELD(std::string, playerName, {}, "My name (text input, shown in the lobby)");
    MEALKIT_FIELD(bool, onlineAvailable, false, "An online room can be made (Epic, Steam)");
    MEALKIT_FIELD(std::string, error, {}, "Why the last action failed");
};

MEALKIT_STRUCT(RoomRowVm) {
    MEALKIT_FIELD(std::string, hostName, {}, "Host name");
    MEALKIT_FIELD(std::string, players, {}, "Players (2/4)");
    MEALKIT_FIELD(std::string, address, {}, "Address");
    MEALKIT_FIELD(bool, compatible, true, "Same version (else it can't be joined)");
    MEALKIT_FIELD(std::string, note, {}, "Why it can't be joined (other version, other data)");
};

MEALKIT_VIEWMODEL(JoinVm) {
    MEALKIT_FIELD(std::string, address, {}, "Address or room code (text input)");
    MEALKIT_FIELD(bool, codes, false, "Room codes work here (a relay or Epic), not only addresses");
    MEALKIT_LIST(RoomRowVm, rooms, 12, "Rooms on the same network");
    MEALKIT_FIELD(bool, noRooms, true, "No rooms found");
    MEALKIT_FIELD(std::string, error, {}, "Why the last action failed");
};

MEALKIT_STRUCT(LobbyRowVm) {
    MEALKIT_FIELD(std::string, name, {}, "Name");
    MEALKIT_FIELD(std::string, choice, {}, "What they picked in the lobby (empty = none)");
    MEALKIT_FIELD(bool, ready, false, "Ready");
    MEALKIT_FIELD(bool, host, false, "Host");
    MEALKIT_FIELD(bool, you, false, "Me");
    MEALKIT_FIELD(mealkit::Color, color, {}, "Player color");
    MEALKIT_FIELD(std::string, ping, {}, "Round trip to the host (\"45 ms\", empty for the host and solo)");
    MEALKIT_FIELD(std::string, input, {}, "Input device (keyboard/mouse, gamepad, touch; empty in solo)");
};

MEALKIT_VIEWMODEL(LobbyVm) {
    MEALKIT_FIELD(std::string, title, {}, "Room name (solo / address / online)");
    MEALKIT_FIELD(bool, connecting, false, "Still connecting");
    MEALKIT_FIELD(bool, isHost, false, "I'm the host");
    MEALKIT_FIELD(bool, offline, false, "Solo");
    MEALKIT_FIELD(bool, online, false, "Online room (Epic, Steam)");
    MEALKIT_FIELD(bool, canInvite, false, "The platform has a window to invite friends");
    MEALKIT_FIELD(std::string, roomCode, {}, "What others type to join (\"123 456\", empty = this room has no code)");
    MEALKIT_FIELD(bool, codeCopied, false, "The code was just copied");
    MEALKIT_FIELD(bool, ready, false, "My ready (toggle)");
    MEALKIT_FIELD(bool, hasChoice, false, "There is something to pick in the lobby (FlowGame::choices)");
    MEALKIT_FIELD(mealkit::u32, choice, 0, "What I picked (select, FlowGame::choices index)");
    MEALKIT_FIELD(bool, hasLocalPlayers, false, "Several can play on this PC (FlowGame::localPlayers)");
    MEALKIT_FIELD(mealkit::u32, localPlayers, 0, "Players on this PC (select: 0 is one player)");
    MEALKIT_FIELD(bool, needPads, false, "Several play on this PC: each further one needs a gamepad");
    MEALKIT_FIELD(bool, canStart, false, "Can start (everyone ready)");
    MEALKIT_FIELD(bool, waiting, false, "Waiting for the host to start");
    MEALKIT_FIELD(bool, needReady, false, "Host: waiting for everyone to be ready");
    MEALKIT_FIELD(std::string, slowWarning, {}, "Players whose ping is over the input delay cap (the match will stutter)");
    MEALKIT_FIELD(std::string, version, {}, "Game version (v0.1.0 (commit))");
    MEALKIT_LIST(LobbyRowVm, players, mealkit::session::kMaxPlayers, "Players");
    MEALKIT_LIST(ChatLineVm, chat, 8, "Chat (recent)");
    MEALKIT_FIELD(std::string, chatDraft, {}, "Chat to send (text input)");
    MEALKIT_FIELD(bool, hasOthers, false, "Other people are here (players button)");
};

MEALKIT_VIEWMODEL(PauseVm) {
    MEALKIT_FIELD(bool, offline, false, "Solo (the game stops)");
    MEALKIT_FIELD(bool, isHost, false, "Host (can go back to the lobby)");
    MEALKIT_FIELD(bool, hasOthers, false, "Other people are here (players button)");
};

MEALKIT_STRUCT(PlayersRowVm) {
    MEALKIT_FIELD(std::string, name, {}, "Name");
    MEALKIT_FIELD(bool, blocked, false, "I blocked them");
    MEALKIT_FIELD(bool, removable, false, "I'm the host and can remove them");
};
MEALKIT_STRUCT(ReasonRowVm) {
    MEALKIT_FIELD(std::string, text, {}, "Why someone is reported");
};
MEALKIT_VIEWMODEL(PlayersVm) {
    MEALKIT_LIST(PlayersRowVm, players, mealkit::session::kMaxPlayers, "The other players of the room");
    MEALKIT_LIST(ReasonRowVm, reasons, 5, "Reasons to choose from while reporting");
    MEALKIT_FIELD(bool, nobody, false, "No other players");
    MEALKIT_FIELD(bool, asking, false, "A question is open (why report, really remove)");
    MEALKIT_FIELD(bool, removing, false, "The question is whether to remove someone");
    MEALKIT_FIELD(std::string, question, {}, "The question");
    MEALKIT_FIELD(std::string, result, {}, "What the last button did");
};

MEALKIT_STRUCT(ResultRowVm) {
    MEALKIT_FIELD(mealkit::u32, rank, 1, "Rank");
    MEALKIT_FIELD(std::string, name, {}, "Name");
    MEALKIT_FIELD(mealkit::u32, score, 0, "Score (the game's number, FlowGame::score)");
    MEALKIT_FIELD(bool, you, false, "Me");
    MEALKIT_FIELD(bool, winner, false, "First place");
    MEALKIT_FIELD(mealkit::Color, color, {}, "Player color");
};

MEALKIT_VIEWMODEL(ResultsVm) {
    MEALKIT_LIST(ResultRowVm, rows, mealkit::session::kMaxPlayers, "Ranking");
    MEALKIT_FIELD(bool, isHost, false, "Host (back to lobby button)");
    MEALKIT_FIELD(mealkit::u32, secondsLeft, 0, "Until everyone goes back to the lobby (host)");
};

MEALKIT_VIEWMODEL(MessageVm) {
    MEALKIT_FIELD(std::string, title, {}, "Title (disconnected / can't join)");
    MEALKIT_FIELD(std::string, text, {}, "Notice (why it disconnected)");
};

} // namespace screens
