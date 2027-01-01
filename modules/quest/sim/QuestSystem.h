// Vendored copy of module-quest 0.2.2; change it in that repo (tools\module.ps1 update), not here.
#pragma once

#include "quest/sim/Quest.h"

#include "mealkit/core/Composition.h"

// The registered system (sim/QuestSystem.cpp, docs/index.md "Designer surface"): its quests are the project's assets/quest/*.quest files
namespace quest {

// What the files hold. Rules and view code read it with runner.fileData<quest::Files>("quest")
struct Files {
    mealkit::sim::Table<QuestRow> table; // files in name order, quests in file order
    Book book;
    u32 numbering = 0;              // changes when quests are numbered differently
    std::vector<std::string> names; // per quest its own name, then "<name>.1" to "<name>.4" for its objectives

    const std::string& name(u32 quest) const { return names[quest * (kMaxObjectives + 1)]; }
    const std::string& name(u32 quest, u32 objective) const { return names[quest * (kMaxObjectives + 1) + 1 + objective]; }
};

// State: the quests of one object, or of everyone when the system is under `kind Match`
MEALKIT_STRUCT(Quests) {
    MEALKIT_FIELD(Log, log, {}, "Quests");
    MEALKIT_FIELD(u32, files, 0, "Which quest files the numbers belong to (edited ones start the log over)");
};

inline const Quests* questsOf(const mealkit::systems::ComponentStore& parts, const char* kind = mealkit::systems::kMatchKind, u32 slot = 0) {
    return parts.find<Quests>(kind, slot, "quest");
}

} // namespace quest
