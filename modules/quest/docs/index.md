# Quests

A quest is a title and up to four things to do, each with a count: pick up 5 logs, light 1 beacon. Quests can wait for one another, start by themselves and run out of time.
- Version 0.2.1, engine 0.9.74 or newer, no other source modules needed
- State: `quest::Log` (whole numbers only: it is hashed, saved in snapshots and rewound like other state)
- Simulation: `sim/Quest.h` (rules), `sim/QuestSave.h` (keeping them between matches), `sim/QuestSystem.h` (module composition), screen: `view/QuestView.h`
- UI: `modules/quest/ui/quest_tracker.ui` (view model `quest::QuestVm`)

![The quest tracker](images/tracker.png)

## In the editor

[Modules] > quest > **Demo**, once the project's game code is built. Press what a player would do and watch three quests: one with an optional part, one that starts by itself after it and has a time limit, and one that has to be taken first. The window ends with the code a game needs for it.

![The quest demo](images/demo.png)

## Writing quests

Copy `modules/quest/assets/tables/quests.table` to your project's `assets/tables/` and edit it in [Tables]. One row is one quest, at most 16.

```
row light_beacon
title Light the beacon
about Bring the fire up before the storm arrives.
after gather_wood
autoStart true
inOrder true
timeLimit 90
objective[0].text Climb the tower
objective[0].count 1
objective[1].text Light the beacon
objective[1].count 1
```

| Field | Meaning |
|---|---|
| `title`, `about`, `objective[n].text` | The text itself, or a key of your strings files for a game in several languages |
| `after` | The quest that has to be completed first (its row name) |
| `autoStart` | Starts as soon as it can. Without it the game starts it, when a player accepts it |
| `inOrder` | An objective counts only once the ones above it are done (optional ones are not waited for) |
| `timeLimit` | Seconds until it fails, 0: no limit |
| `objective[n].count` | How many. 0: the objective is not used |
| `objective[n].optional` | The quest is completed without it |

A quest is completed at the moment its last needed objective is done, so an optional one has to be finished before that.

## Adding

```
tools\module.ps1 add -Project <your project> quest
```

```cpp
// sim/World.h: one log everyone shares. For a log per player, put it in PlayerSlot instead
#include "quest/sim/Quest.h"
using quest::QuestRow;
MEALKIT_TABLE(QuestRow, "tables/quests.table", 0);
MEALKIT_FIELD(quest::Log, quests, {}, "Quests");       // in WorldState
quest::Book book;                                      // in World, beside the tables (not state)

// At match start, with the loaded table
std::vector<std::string> errors;
if (!quest::compile(questTable, book, errors)) ...     // log the errors: they name the row and what is wrong
for (const quest::Change& c : quest::reset(state.quests, book, tick)) onQuest(c);

// Every tick, and where something happens that counts
for (const quest::Change& c : quest::step(state.quests, book, tick)) onQuest(c);
for (const quest::Change& c : quest::count(state.quests, book, kGatherWood, 0, 1, tick)) onQuest(c);

// What a quest gives is your game's rule
void World::onQuest(const quest::Change& c) {
    if (c.what == quest::What::Completed) state.gold += 50;
}
```

`kGatherWood` is the row's index; keep `questTable.find("gather_wood")` from match start. Every function that changes something returns what happened, in order, including quests that opened or started because of it.

## The tracker

```cpp
quest::fill(vm, state.quests, book, questTable, quest::tracked(state.quests, book, chosen), tick, ctx.strings);
```

`tracked` gives the quest the player chose while it is active, otherwise the first active one. With `inOrder` the tracker shows only the objectives that count already. Put `use tracker modules/quest/ui/quest_tracker.ui` in your HUD, or copy the file to change its look.

## Saving

```cpp
MEALKIT_FIELD(quest::Saved, quests, {}, "Quests");     // in SaveData

save.quests = quest::save(state.quests, book, tick);                                    // when the match ends
for (const quest::Change& c : quest::load(state.quests, book, saved, tick)) onQuest(c); // at match start, instead of reset
```

Saved quests are found again by their row name, so a new version of your game may add, remove and move rows. Renaming a row loses its progress. In multiplayer every peer needs the same `saved`: send the host's with the match start data.

## Designer surface

System `quest`, for module composition (engine docs/MODULES.md "Composition"). Its quests are the files `assets/quest/*.quest`, at most 16 in all, with the fields of the table above. A quest is picked by its name:

```
@format quest 1

quest gather_wood
  title Gather firewood
  about The camp fire is going out.
  objective[0].text Pick up logs
  objective[0].count 5
  objective[1].text Find dry grass
  objective[1].count 1
  objective[1].optional true
```

```
kind Match
  use quest
```

Under `kind Match` everyone shares the quests. Under a kind of your objects (`Pawn`) each one has its own. The engine's kit `quest` adds all of this to a project, with a first quest that a conversation gives and rewards.

```
row accept
when dialogue.event
from accept_wood
run quest.start
with gather_wood

row log_picked_up
when objects.trigger.enter
from logs
run quest.count
with gather_wood

row wood_done
when quest.completed
from gather_wood
run dialogue.start
with ranger.thanks
```

`accept_wood` is what a conversation says with `<<event accept_wood>>`. `with gather_wood` counts the first objective, `with gather_wood.2` the second. With the `dialogue` module's actions `set` and `clear`, a row can also turn a story flag on, so the ranger has another choice to offer once the quest is done.

| | |
|---|---|
| Attaches to | the match (`kind Match`) or any object |
| Numbers | none of its own: each quest's are in its file |
| Rows | `assets/quest/*.quest`. `quests.table` is for games that call the functions |
| Scene objects | none |
| Events | `started`, `objectiveDone`, `completed`, `failed`. `from` picks one by name: `gather_wood`, for objectives `gather_wood.1` |
| Actions | `start`, `count` (`amount` more for an objective), `fail`, `abandon`, each with the quest's name in `with` |
| UI bindings | `quest::QuestVm`: `open`, `title`, `about`, `timed`, `time`, `objectives` (`text`, `amount`, `counted`, `done`, `optional`) |
| Rule conditions and effects | none |

**Respawns.** On `kind Pawn`, a character's quests and their progress belong to that one character object. If your game makes a new Pawn at every respawn (projects from the templates do after a fall), the new one starts over. Either let the same Pawn come back, as `health` does with `respawn`, or have the game declare a `Player` kind and put the system there. That takes a little code: `systems.setup(composition, {"Pawn", "Player"}, ...)`, `systems.place(state.parts, "Player", slot, tick)` for every player at match start and when one joins, and `mealkit::sim::Id<PlayerSlot>{slot, 1}` as the id for `systems.act`. A flow row stays with the object that reported the event, so it does not reach from a `Pawn` system to a `Player` system.

The tracker of composed quests, in view code:

```cpp
#include "quest/sim/QuestSystem.h"
const quest::Files* files = runner.fileData<quest::Files>("quest");
if (const quest::Quests* q = quest::questsOf(state.parts))
    quest::fill(vm, q->log, files->book, files->table, quest::tracked(q->log, files->book), tick, ctx.strings);
```

A mistake in a file is named with its line when the match starts, and then there are no quests. Adding, removing or renaming a quest while a match runs in the editor starts all of them over.

## Rules

- Only active quests count. `count` stops at the objective's number.
- `setProgress` may also lower a number (a carried item was dropped), as long as the quest is active.
- Time runs in ticks: a quest fails on exactly the same tick on every peer.
- `start` on a failed quest begins it again from nothing, with the whole time.

## Reference

| Function | What it does |
|---|---|
| `compile`, `check` | Table rows to rules, with what is wrong in them |
| `reset`, `step` | Match start; every tick (time limits) |
| `count`, `setProgress` | Progress |
| `start`, `fail`, `abandon` | Beginning and ending by the game |
| `status`, `active`, `objectiveOpen`, `objectiveDone`, `remaining` | Queries |
| `save`, `load` (`QuestSave.h`) | Keeping quests between matches |
| `Files`, `questsOf` (`QuestSystem.h`) | The composed system's quests and their state, for rules and view code |
| `fill`, `tracked`, `clockText` (`QuestView.h`) | Tracker values |

## Version history

- 0.2.2: the game text in Japanese, Chinese (Simplified and Traditional), Spanish, French, German and Brazilian Portuguese (machine translated)
- 0.2.1: the docs say what a respawn resets on `kind Pawn`, and how to keep it
- 0.2.0: the composed system reads quests from `assets/quest/*.quest` and picks them by name. It replaces the numbered settings (`quest[0]...` in `game.compose`, `count1`, `completed1`). Needs engine 0.9.74
- 0.1.0: first version
