# Screen flow

The screens around a match: title → menu → solo, create a room, join (LAN rooms, an address or a room code) or an online room → lobby (names, ready, one lobby choice, chat) → loading → match (chat, pause) → results → back to the lobby. On a disconnect or a refused connection, a notice explains why and returns to the menu.

- Version 0.6.0, engine 0.9, requires the engine modules `game`, `ui`, `loc` 0.2, `settings`, `input`, `session`
- Code: `app/Flow.h` (`screens::Flow`), view models `app/Screens.h`, the chat line `view/Chat.h` (for your HUD view model)
- Screens: `modules/screens/ui/{title,menu,join,lobby,players,loading,pause,results,message}.ui`, text `modules/screens/strings/<lang>.txt`

Until engine 0.9.8 new projects got a copy of this code in `source/app/Flow.*` and `Screens.h` and the screens in `assets/ui/`. A project with that copy can keep it, or delete it and add this module (the calls are the same apart from the save and chat arguments below).

## In the editor

[Modules] > screens > **Demo**, once the project's game code is built. The whole flow as a map to walk through: each screen's buttons, where they lead, and what the game has to report. The window ends with the code a game needs for it.

![The screens demo](images/demo.png)

**Screens** lists the screens and whether each comes from the module or from your project. *Make my own copy* puts the module's file in `assets/ui/` for you to edit; deleting the copy brings the module's back. Below it, the module's text beside your own.

![The Screens window](images/screens.png)

## Designer surface

System `screens`, a view system: composition turns the screen flow on and gives its numbers (engine docs/MODULES.md "Registered systems").

| | |
|---|---|
| Attaches to | `kind Match` |
| Numbers | `screens::Tuning`: `resultsSeconds`, `chatShowSeconds` (`app/ScreensSystem.h`; `screens::applyTuning` fills `FlowGame`) |
| Rows | none |
| Scene objects | none |
| Events | none |
| Actions | none |
| UI bindings | the module's own `.ui` screens |
| Rule conditions and effects | none |

View code reads them with `runner.viewSettings<screens::Tuning>("screens")`. A composition mismatch is named by `screens` 0.1.2 and later.

## Adding

```
tools\module.ps1 add -Project <your project> screens
```

The project also needs these input actions in `assets/input.bindings`: `ui.confirm`, `ui.back`, `menu.pause`, `chat.open` (and `menu.settings` for the settings screen), and the engine's `assets/ui/settings.ui` and `theme.ui` as in a new project.

Then call it from your `GameInstance` (`source/app/GameSession.h`):

```cpp
#include "screens/app/Flow.h"

class GameSession final : public mealkit::game::GameInstance {
    bool menus() const override { return true; } // the game draws title/menu/lobby/results
    ...
    screens::Flow m_flow;
};
```

Every frame, at the start of `update`, tell it about the match and give it the save fields and the HUD chat fields:

```cpp
// source/app/GameSession.cpp
screens::FlowGame flow;
flow.playerColors = look.playerColors;
if (started()) {
    const WorldState& s = sim().world().state;
    flow.inMatch = true;
    flow.results = s.flow.phase == matchflow::FlowPhase::Results; // your own "match over" works too
    flow.playerCount = s.playerCount;
    for (u32 i = 0; i < s.playerCount; ++i) flow.score[i] = s.slots[i].score;
}
m_flow.update(ctx, flow, screens::saveFields(m_save), screens::hudChat(m_hudVm, m_hud), dt);
if (m_flow.takeSaveChanged()) mealkit::game::writeSave(m_save, ctx.userFolder, "progress", kSaveVersion);
```

- `saveFields(save)` points at `save.playerName` (`std::string`) and `save.lobbyChoice` (`u32`). Pass `screens::FlowSave{}` to save nothing.
- `hudChat(vm, screen)` points at a HUD view model with `MEALKIT_LIST(screens::ChatLineVm, chat, 5, ...)`, `chatOpen`, `chatDraft` and a text input named `chatInput` in its `.ui`. Pass `screens::FlowChat{}` for no chat during matches (the lobby still has chat).
- `blocksInput()` is true while a menu, pause, chat or results is open: send no game input and keep the camera still. `pausesSimulation()` is true while a solo game is paused.
- `Flow::playerName(session, slot)` is the lobby name of a player, for name tags and score lists.

### Lobby choice

`FlowGame::choices` lists string keys of what a player can pick in the lobby (a character, a team, a car), and `memberChoice` reads another player's pick from their loadout. The module's `lobby.ui` names three options `lobby.option1..3`: give them your names in your `assets/strings/<lang>.txt` (`lobby.option1 = Knight`), or copy `lobby.ui` and change its `select` line for more options. The pick is saved in `lobbyChoice`; put it in the match with `game::setLoadout` in `GameInstance::lobby`.

### Several players on one PC

`FlowGame::localPlayers` is how many your game takes on one PC (split screen or a shared camera, up to 4). Above 1 the lobby shows "On this PC", in solo and in online rooms, and hands the choice to the engine (`MatchService::setLocalPlayers`): each further player gets a place in the room and a gamepad. Anyone's `menu.pause` opens the pause screen. Your game asks for everyone's input and draws the views: engine docs/CODING_MODEL.md "Several players on one PC". With an engine older than 0.9.74, leave it at 1.

### Chat, names and players who misbehave

Needs engine 0.9.75 (`game::Moderation`); with an older one everything is shown as written and the buttons only let the host remove someone.

- **Players** in the lobby and the pause menu opens the players screen (`players.ui`): block or unblock, report with a reason, and for the host remove. A blocked player's chat is hidden; for voice chat call `m_voice.setBlockedPlayers(ctx.moderation.blockedMask(ctx.session))` each frame.
- Bad words in chat and names are shown as `***`. The module has a short start in `assets/strings/words/en.txt` and `ko.txt`; put your game's own list in your `assets/strings/words/<lang>.txt`. Players switch it off in the settings (`gameplay.chatFilter`).
- For names your game draws itself (name tags, score lists), use `Flow::playerName(ctx, slot)`: the same name with bad words hidden.
- A lobby or pause screen you copied has no Players button yet: give a button the action `players.open`.

### Room codes

With engine 0.9.119 or later, a room others can reach by code (the engine manual, "Multiplayer": Epic Online Services or a relay server) shows it in the lobby, with a **Copy** button. The others type it in the join screen's text field. A lobby or join screen you copied doesn't have these yet: show `{roomCode}` and give a button the action `lobby.copyCode`.

### Screen reader

With the player setting "Read menus aloud", the screens say their title, the button the focus is on, errors and status lines, who joined or left the lobby, and chat lines of others.

## Changing the screens

The flow opens `assets/ui/<name>.ui` when your project has one, else the module's. To restyle a screen, copy it from `modules/screens/ui/` to `assets/ui/` and edit your copy: the module stays unmodified, so `module.ps1 update` keeps working. Text works the same way: a line in your `assets/strings/<lang>.txt` replaces the module's line with the same key.

## How it works

Only the engine's `ctx.match` (`game::MatchService`) opens and closes sessions; the flow calls `playOffline`, `host`, `hostOnline`, `join`, `start`, `returnToLobby` and `leave`. Which screen is shown follows `ctx.match.phase()` and `FlowGame::inMatch`. The results screen opens when the game sets `results`, which should come from simulation state so every peer opens it on the same tick; the host sends everyone back to the lobby after `resultsSeconds`.

## Version history

- 0.6.0: the lobby shows the room code with a Copy button and the join screen says that it takes codes (relay rooms and Epic lobbies, engine 0.9.119); "Play online" instead of "Play with Steam friends"; the invite button only where the platform has an invite window; a room that can't be opened or entered says so in the player's language
- 0.5.2: the game text in Japanese, Chinese (Simplified and Traditional), Spanish, French, German and Brazilian Portuguese (machine translated)
- 0.5.0: the players screen (block, report, remove), bad words hidden in chat and names, spoken labels for the screen reader
- 0.4.0: the lobby lets the player choose how many play on this PC (`FlowGame::localPlayers`)
- 0.3.3: the composed numbers in a header (`app/ScreensSystem.h`), so a game can read them
- 0.3.2: short summary, features, Korean text, cover and demo clip for the registry site
- 0.3.1: the text for a player the host removed
- 0.3.0: demo in the editor, and the Screens window (`editor/`)
- 0.1.0: first version, from the engine 0.9.7 sample's `app/Flow.*` and screens: save and HUD chat passed as `FlowSave`/`FlowChat`, screens overridable from `assets/ui/`, lobby options `lobby.option1..3`, the title no longer skips on `jump`
