// Vendored copy of module-quest 0.1.0; change it in that repo (tools\module.ps1 update), not here.
#pragma once

#include "quest/sim/Quest.h"

// The registered system's settings (sim/QuestSystem.cpp, docs/index.md "Designer surface")
namespace quest {

inline constexpr u32 kComposedQuests = 4;

MEALKIT_STRUCT(ObjectiveTuning) {
    MEALKIT_FIELD(u32, count, 0, "How many (0: this objective isn't used)");
    MEALKIT_FIELD(bool, optional, false, "The quest can be completed without it");
};

MEALKIT_STRUCT(QuestTuning) {
    MEALKIT_FIELD(u32, after, 0, "Waits until this quest is completed (its number, 0: none)");
    MEALKIT_FIELD(bool, autoStart, true, "Starts by itself as soon as it can");
    MEALKIT_FIELD(bool, inOrder, false, "Objectives count one after another");
    MEALKIT_FIELD(mealkit::Ticks, timeLimit, {}, "Time limit (s, 0: none)");
    MEALKIT_ARRAY(ObjectiveTuning, kMaxObjectives, objective, "Objectives");
};

// Quests without an objective are not used. Numbers in actions count from 1.
MEALKIT_STRUCT(Tuning) {
    MEALKIT_ARRAY(QuestTuning, kComposedQuests, quest, "Quests");
};

// The settings as rules: for view code that shows a composed log. A quest that can't work (see check) is left out: it stays locked.
inline Book bookOf(const Tuning& t) {
    Book book;
    book.count = kComposedQuests;
    for (u32 q = 0; q < kComposedQuests; ++q) {
        const QuestTuning& from = t.quest[q];
        Def& d = book.quest[q];
        d.key = q + 1;
        d.autoStart = from.autoStart;
        d.inOrder = from.inOrder;
        d.timeLimit = from.timeLimit.value;
        d.after = from.after ? from.after - 1 : kNone;
        for (u32 o = 0; o < kMaxObjectives && from.objective[o].count; ++o) {
            d.objective[o] = {from.objective[o].count, from.objective[o].optional};
            d.objectiveCount = o + 1;
        }
    }
    for (u32 q = 0; q < kComposedQuests; ++q) {
        bool required = false;
        for (const Objective& o : book.quest[q].objective) required = required || (o.count && !o.optional);
        if (!required) book.quest[q].after = q; // nothing to do in it: waits for itself, so it never opens
    }
    return book;
}

} // namespace quest
