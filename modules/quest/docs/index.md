# Quests

A quest is a title and up to four things to do, each with a count: pick up 5 logs, light 1 beacon. Quests can wait for one another, start by themselves and run out of time.
- Version 0.1.0, engine 0.9, no other source modules needed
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

System `quest`, for module composition (engine docs/MODULES.md "Composition"). Each object that uses it has its own quests, up to 4, written as settings in `game.compose` instead of the table:

```
kind Pawn
  use quest
    quest[0].objective[0].count 5
    quest[1].after 1
    quest[1].timeLimit 90
    quest[1].objective[0].count 1
```

```
row log_picked_up
when objects.trigger.enter
from logs
run quest.count1
target Other
amount 1
```

| | |
|---|---|
| Attaches to | any object |
| Numbers | per quest `after` (a quest's number, 0: none), `autoStart` (on unless you turn it off), `inOrder`, `timeLimit`, `objective[0..3].count` and `.optional` |
| Rows | `quests.table` for games that call the functions; the composed system uses the settings above |
| Scene objects | none |
| Events | `started`, `objectiveDone`, `completed`, `failed`, and for one quest `completed1` to `completed4`, `failed1` to `failed4` |
| Actions | `count1` to `count4` (one more for that objective), `start`, `fail`, `abandon`. The amount is the quest's number, 1 to 4 |
| UI bindings | `quest::QuestVm`: `open`, `title`, `about`, `timed`, `time`, `objectives` (`text`, `amount`, `counted`, `done`, `optional`) |
| Rule conditions and effects | none |

A quest without an objective that has to be done, or one that waits for a quest that isn't there, never opens.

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
| `bookOf` (`QuestSystem.h`) | The rules of the composed system, for view code |
| `fill`, `tracked`, `clockText` (`QuestView.h`) | Tracker values |

## Version history

- 0.1.0: first version
