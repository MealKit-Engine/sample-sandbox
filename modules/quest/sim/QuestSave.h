// Vendored copy of module-quest 0.2.2; change it in that repo (tools\module.ps1 update), not here.
#pragma once

#include "quest/sim/Quest.h"

// Keeping quests between matches (docs/index.md "Saving"). Saved is a field for the game's SaveData. Quests are found again by their row
// id, so rows may be added, removed and moved between versions of the game.
// In multiplayer a log that affects the match must be the same on every peer: send Saved with the match start data, then load() it.
namespace quest {

MEALKIT_STRUCT(SavedQuest) {
    MEALKIT_FIELD(u64, key, 0, "Quest (0: unused)");
    MEALKIT_FIELD(Status, status, Status::Locked, "Status");
    MEALKIT_ARRAY(u32, kMaxObjectives, progress, "Progress per objective");
    MEALKIT_FIELD(u32, ticksLeft, 0, "Time left (ticks)");
};

MEALKIT_STRUCT(Saved) {
    MEALKIT_ARRAY(SavedQuest, kMaxQuests, quests, "Quests");
};

inline Saved save(const Log& log, const Book& book, u32 tick) {
    Saved out;
    for (u32 q = 0; q < book.count; ++q) {
        out.quests[q].key = book.quest[q].key;
        out.quests[q].status = log.quests[q].status;
        out.quests[q].progress = log.quests[q].progress;
        out.quests[q].ticksLeft = remaining(log, book, q, tick);
    }
    return out;
}

// Replaces the log. Quests the save doesn't know begin as in reset(); one that waits for a completed quest is opened.
// Values that no longer fit the table (a lower count, a removed quest) are brought back in range.
inline Changes load(Log& log, const Book& book, const Saved& saved, u32 tick) {
    log = {};
    Changes changes;
    bool known[kMaxQuests] = {};
    for (u32 q = 0; q < book.count; ++q) {
        const Def& d = book.quest[q];
        for (const SavedQuest& s : saved.quests) {
            if (s.key == 0 || s.key != d.key) continue;
            if (static_cast<u8>(s.status) > static_cast<u8>(Status::Failed)) break; // not a save of ours
            Entry& e = log.quests[q];
            e.status = s.status;
            for (u32 o = 0; o < d.objectiveCount; ++o) e.progress[o] = s.progress[o] < d.objective[o].count ? s.progress[o] : d.objective[o].count;
            if (e.status == Status::Active && d.timeLimit) // a limit added since the save starts in full
                e.deadline.start(tick, s.ticksLeft && s.ticksLeft < d.timeLimit ? s.ticksLeft : d.timeLimit);
            known[q] = e.status != Status::Locked;
            break;
        }
    }
    // An active quest whose counts were lowered to what is already there is complete
    for (u32 q = 0; q < book.count; ++q) {
        if (!active(log, q)) continue;
        bool done = true;
        for (u32 o = 0; o < book.quest[q].objectiveCount; ++o)
            done = done && (book.quest[q].objective[o].optional || objectiveDone(log, book, q, o));
        if (done) {
            log.quests[q].status = Status::Completed;
            log.quests[q].deadline = {};
            changes.add(What::Completed, q);
        }
    }
    for (u32 q = 0; q < book.count; ++q) {
        const u32 after = book.quest[q].after;
        if (!known[q] && (after == kNone || status(log, after) == Status::Completed)) detail::unlock(log, book, q, tick, changes);
    }
    return changes;
}

} // namespace quest
