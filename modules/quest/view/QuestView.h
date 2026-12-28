// Vendored copy of module-quest 0.1.0; change it in that repo (tools\module.ps1 update), not here.
#pragma once

#include "quest/sim/Quest.h"

#include <string>
#include <string_view>

// Quest tracker values for a view model (assets/ui/quest_tracker.ui). Fill it every frame with fill().
namespace quest {

MEALKIT_STRUCT(ObjectiveVm) {
    MEALKIT_FIELD(std::string, text, {}, "Objective text");
    MEALKIT_FIELD(std::string, amount, {}, "Progress, \"2 / 5\"");
    MEALKIT_FIELD(bool, counted, false, "Needs more than one (show the progress)");
    MEALKIT_FIELD(bool, done, false, "Done");
    MEALKIT_FIELD(bool, optional, false, "Optional");
};

MEALKIT_VIEWMODEL(QuestVm) {
    MEALKIT_FIELD(bool, open, false, "A quest is shown");
    MEALKIT_FIELD(std::string, title, {}, "Title");
    MEALKIT_FIELD(std::string, about, {}, "Description");
    MEALKIT_FIELD(bool, timed, false, "Has a time limit");
    MEALKIT_FIELD(std::string, time, {}, "Time left, \"1:05\"");
    MEALKIT_LIST(ObjectiveVm, objectives, kMaxObjectives, "Objectives");
};

// Text of a key: the strings file line when there is one, otherwise the text itself (as written in the table).
// `strings` is anything with has(key) and get(key), such as ctx.strings (mealkit::loc::Strings).
template <class Strings>
inline std::string_view textOf(const Strings& strings, const std::string& key) {
    if (key.empty()) return {};
    if (strings.has(key)) return strings.get(key);
    return key;
}

// The quest a tracker shows: `chosen` while it is active, otherwise the first active one (kNone: nothing to show)
inline u32 tracked(const Log& log, const Book& book, u32 chosen = kNone) {
    if (chosen < book.count && active(log, chosen)) return chosen;
    for (u32 q = 0; q < book.count; ++q)
        if (active(log, q)) return q;
    return kNone;
}

// "1:05", rounded up so it reads 0:00 only when the time is up
inline std::string clockText(u32 ticks, u32 ticksPerSecond) {
    const u32 seconds = ticksPerSecond ? (ticks + ticksPerSecond - 1) / ticksPerSecond : 0;
    const u32 rest = seconds % 60;
    return std::to_string(seconds / 60) + (rest < 10 ? ":0" : ":") + std::to_string(rest);
}

// Shows quest `quest` (see tracked). Objectives that don't count yet (inOrder) are left out.
template <class Strings>
inline void fill(QuestVm& vm, const Log& log, const Book& book, const mealkit::sim::Table<QuestRow>& table, u32 quest, u32 tick, const Strings& strings) {
    vm.open = quest < book.count && quest < table.size() && active(log, quest);
    vm.objectivesCount = 0;
    if (!vm.open) {
        vm.timed = false;
        return;
    }
    const QuestRow& row = table[quest];
    vm.title.assign(textOf(strings, row.title));
    vm.about.assign(textOf(strings, row.about));
    vm.timed = book.quest[quest].timeLimit > 0;
    vm.time = vm.timed ? clockText(remaining(log, book, quest, tick), mealkit::reflect::tickRate()) : std::string();
    for (u32 o = 0; o < book.quest[quest].objectiveCount; ++o) {
        const bool done = objectiveDone(log, book, quest, o);
        if (!done && !objectiveOpen(log, book, quest, o)) continue;
        const Objective& rule = book.quest[quest].objective[o];
        ObjectiveVm& out = vm.objectives[vm.objectivesCount++];
        out.text.assign(textOf(strings, row.objective[o].text));
        out.amount = std::to_string(log.quests[quest].progress[o]) + " / " + std::to_string(rule.count);
        out.counted = rule.count > 1;
        out.done = done;
        out.optional = rule.optional;
    }
}

} // namespace quest
