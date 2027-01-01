// Vendored copy of module-quest 0.2.2; change it in that repo (tools\module.ps1 update), not here.
#pragma once

#include "mealkit/core/Reflect.h"
#include "mealkit/sim/Table.h"
#include "mealkit/sim/TickTimer.h"

#include <string>
#include <vector>

// Quests (docs/index.md): a quest has up to 4 objectives, each done when its count is reached. Quests can wait for another one,
// start by themselves and run out of time. The texts and numbers are table rows (QuestRow); compile() turns them into a Book
// without strings, kept in the World beside its tables. The state (Log) goes in WorldState for quests everyone shares, or in
// PlayerSlot for one log per player. It holds only integers, so it hashes, snapshots and rolls back like any other field.
// What a quest counts and what it gives is the game's job: it calls count() and reads the returned Changes.
namespace quest {

using mealkit::i32;
using mealkit::u32;
using mealkit::u64;
using mealkit::u8;

inline constexpr u32 kMaxQuests = 16;
inline constexpr u32 kMaxObjectives = 4;
inline constexpr u32 kNone = 0xFFFFFFFFu;

// ---------------------------------------------------------------- What a designer writes

MEALKIT_STRUCT(ObjectiveRow) {
    MEALKIT_VIEW_FIELD(std::string, text, "", "Text (or a strings key)");
    MEALKIT_FIELD(u32, count, 0, "How many (0: this objective isn't used)");
    MEALKIT_FIELD(bool, optional, false, "The quest can be completed without it");
};

MEALKIT_STRUCT(QuestRow) {
    MEALKIT_VIEW_FIELD(std::string, title, "", "Title (or a strings key)");
    MEALKIT_VIEW_FIELD(std::string, about, "", "Description (or a strings key)");
    MEALKIT_FIELD(std::string, after, "", "Waits until this quest is completed (row id, empty: none)");
    MEALKIT_FIELD(bool, autoStart, false, "Starts by itself as soon as it can");
    MEALKIT_FIELD(bool, inOrder, false, "Objectives count one after another");
    MEALKIT_FIELD(mealkit::Ticks, timeLimit, {}, "Time limit (s, 0: none)");
    MEALKIT_ARRAY(ObjectiveRow, kMaxObjectives, objective, "Objectives");
};

// ---------------------------------------------------------------- Rules used by the simulation (no strings, not state)

struct Objective {
    u32 count = 0;
    bool optional = false;
};

struct Def {
    u64 key = 0;       // of the row id: finds the quest again in a save after rows moved
    u32 after = kNone; // index of the quest it waits for
    bool autoStart = false;
    bool inOrder = false;
    u32 timeLimit = 0; // ticks
    u32 objectiveCount = 0;
    Objective objective[kMaxObjectives];
};

struct Book {
    Def quest[kMaxQuests];
    u32 count = 0;
};

// ---------------------------------------------------------------- State

// Locked: waits for another quest. Available: can be started.
MEALKIT_ENUM(Status, u8, Locked, Available, Active, Completed, Failed)

MEALKIT_STRUCT(Entry) {
    MEALKIT_FIELD(Status, status, Status::Locked, "Status");
    MEALKIT_ARRAY(u32, kMaxObjectives, progress, "Progress per objective");
    MEALKIT_FIELD(mealkit::sim::TickTimer, deadline, {}, "Time is up at (quests with a limit)");
};

MEALKIT_STRUCT(Log) {
    MEALKIT_ARRAY(Entry, kMaxQuests, quests, "Quests");
};

// ---------------------------------------------------------------- What happened

MEALKIT_ENUM(What, u8, Unlocked, Started, Progress, ObjectiveDone, Completed, Failed)

struct Change {
    What what = What::Unlocked;
    u32 quest = kNone;
    u32 objective = kNone; // Progress and ObjectiveDone
};

// The changes of one call, in the order they happened. One call can report at most: its own two, then Unlocked and Started for
// each other quest, or Failed for each.
struct Changes {
    static constexpr u32 kCapacity = 2 + kMaxQuests * 2;
    Change change[kCapacity];
    u32 count = 0;

    void add(What what, u32 quest, u32 objective = kNone) {
        if (count < kCapacity) change[count++] = {what, quest, objective};
    }
    const Change* begin() const { return change; }
    const Change* end() const { return change + count; }
    explicit operator bool() const { return count > 0; }
};

// ---------------------------------------------------------------- Loading

// Checks a Book and works out objectiveCount. Problems go to errors as "<name>: message", with names[i] for quest i.
inline bool check(Book& book, const std::vector<std::string>& names, std::vector<std::string>* errors) {
    bool ok = true;
    const auto problem = [&](u32 q, const std::string& message) {
        ok = false;
        if (errors) errors->push_back((q < names.size() ? names[q] : "quest " + std::to_string(q + 1)) + ": " + message);
    };
    for (u32 q = 0; q < book.count; ++q) {
        Def& d = book.quest[q];
        d.objectiveCount = 0;
        bool required = false, gap = false;
        for (u32 o = 0; o < kMaxObjectives; ++o) {
            if (d.objective[o].count == 0) {
                gap = true;
                continue;
            }
            if (gap) problem(q, "objective " + std::to_string(o + 1) + " comes after an unused one");
            d.objectiveCount = o + 1;
            required = required || !d.objective[o].optional;
        }
        if (!required) problem(q, "needs an objective with a count that is not optional");
        // Following `after` must reach a quest that waits for nothing
        u32 at = q;
        for (u32 steps = 0; at != kNone && at < book.count && steps <= book.count; ++steps) at = book.quest[at].after;
        if (at != kNone) problem(q, at < book.count ? "waits for itself (follow the 'after' quests)" : "waits for an unknown quest");
    }
    return ok;
}

// Table rows to a Book, at match start. false (errors say why) leaves the book empty.
inline bool compile(const mealkit::sim::Table<QuestRow>& table, Book& book, std::vector<std::string>& errors) {
    book = {};
    if (table.size() > kMaxQuests) {
        errors.push_back("quests: " + std::to_string(table.size()) + " rows, at most " + std::to_string(kMaxQuests));
        return false;
    }
    bool ok = true;
    book.count = table.size();
    for (u32 q = 0; q < book.count; ++q) {
        const QuestRow& row = table[q];
        Def& d = book.quest[q];
        d.key = mealkit::fnv1a(table.id(q).c_str());
        d.autoStart = row.autoStart;
        d.inOrder = row.inOrder;
        d.timeLimit = row.timeLimit.value;
        for (u32 o = 0; o < kMaxObjectives; ++o) d.objective[o] = {row.objective[o].count, row.objective[o].optional};
        if (row.after.empty()) continue;
        d.after = table.find(row.after);
        if (d.after != mealkit::kNoRow) continue;
        errors.push_back(table.id(q) + ": waits for unknown quest '" + row.after + "'");
        d.after = kNone;
        ok = false;
    }
    ok = check(book, table.ids, &errors) && ok;
    if (!ok) book = {};
    return ok;
}

// ---------------------------------------------------------------- Questions

inline Status status(const Log& log, u32 quest) { return quest < kMaxQuests ? log.quests[quest].status : Status::Locked; }
inline bool active(const Log& log, u32 quest) { return status(log, quest) == Status::Active; }

inline bool objectiveDone(const Log& log, const Book& book, u32 quest, u32 objective) {
    return quest < book.count && objective < book.quest[quest].objectiveCount &&
           log.quests[quest].progress[objective] >= book.quest[quest].objective[objective].count;
}

// The objective counts now: the quest is active, and with inOrder every earlier objective that is not optional is done
inline bool objectiveOpen(const Log& log, const Book& book, u32 quest, u32 objective) {
    if (!active(log, quest) || quest >= book.count || objective >= book.quest[quest].objectiveCount) return false;
    if (!book.quest[quest].inOrder) return true;
    for (u32 o = 0; o < objective; ++o)
        if (!book.quest[quest].objective[o].optional && !objectiveDone(log, book, quest, o)) return false;
    return true;
}

// Ticks left of a time limit (0 when the quest is not active or has no limit)
inline u32 remaining(const Log& log, const Book& book, u32 quest, u32 tick) {
    if (!active(log, quest) || quest >= book.count || !book.quest[quest].timeLimit) return 0;
    return log.quests[quest].deadline.remaining(tick);
}

// ---------------------------------------------------------------- Rules

namespace detail {

inline void start(Log& log, const Book& book, u32 quest, u32 tick, Changes& changes) {
    Entry& e = log.quests[quest];
    e = {};
    e.status = Status::Active;
    if (book.quest[quest].timeLimit) e.deadline.start(tick, book.quest[quest].timeLimit);
    changes.add(What::Started, quest);
}

inline void unlock(Log& log, const Book& book, u32 quest, u32 tick, Changes& changes) {
    log.quests[quest].status = Status::Available;
    changes.add(What::Unlocked, quest);
    if (book.quest[quest].autoStart) start(log, book, quest, tick, changes);
}

inline void complete(Log& log, const Book& book, u32 quest, u32 tick, Changes& changes) {
    log.quests[quest].status = Status::Completed;
    log.quests[quest].deadline = {};
    changes.add(What::Completed, quest);
    for (u32 q = 0; q < book.count; ++q)
        if (book.quest[q].after == quest && log.quests[q].status == Status::Locked) unlock(log, book, q, tick, changes);
}

} // namespace detail

// A new log: quests that wait for nothing become available, or start if they do so by themselves. Call at match start.
inline Changes reset(Log& log, const Book& book, u32 tick) {
    log = {};
    Changes changes;
    for (u32 q = 0; q < book.count; ++q)
        if (book.quest[q].after == kNone) detail::unlock(log, book, q, tick, changes);
    return changes;
}

// Starts an available quest, or a failed one again from the beginning. Nothing happens otherwise.
inline Changes start(Log& log, const Book& book, u32 quest, u32 tick) {
    Changes changes;
    if (quest < book.count && (status(log, quest) == Status::Available || status(log, quest) == Status::Failed))
        detail::start(log, book, quest, tick, changes);
    return changes;
}

// Sets an objective's progress (kept between 0 and its count), for things that can be lost again: carried items, held points.
// Going down is allowed while the quest is active. Reaching the last count that is needed completes the quest at once.
inline Changes setProgress(Log& log, const Book& book, u32 quest, u32 objective, u32 value, u32 tick) {
    Changes changes;
    if (!objectiveOpen(log, book, quest, objective)) return changes;
    const Def& d = book.quest[quest];
    u32& progress = log.quests[quest].progress[objective];
    const u32 target = d.objective[objective].count;
    if (value > target) value = target;
    if (value == progress) return changes;
    progress = value;
    changes.add(value == target ? What::ObjectiveDone : What::Progress, quest, objective);
    for (u32 o = 0; o < d.objectiveCount; ++o)
        if (!d.objective[o].optional && !objectiveDone(log, book, quest, o)) return changes;
    detail::complete(log, book, quest, tick, changes);
    return changes;
}

// Adds to an objective. Ignored while the objective is not open (see objectiveOpen).
inline Changes count(Log& log, const Book& book, u32 quest, u32 objective, u32 amount, u32 tick) {
    if (!objectiveOpen(log, book, quest, objective)) return {};
    const u32 now = log.quests[quest].progress[objective];
    const u32 room = book.quest[quest].objective[objective].count - now;
    return setProgress(log, book, quest, objective, now + (amount < room ? amount : room), tick);
}

// Ends an active quest without completing it. start() begins it again.
inline Changes fail(Log& log, const Book& book, u32 quest) {
    Changes changes;
    if (quest >= book.count || !active(log, quest)) return changes;
    log.quests[quest].status = Status::Failed;
    log.quests[quest].deadline = {};
    changes.add(What::Failed, quest);
    return changes;
}

// Puts an active quest back to available, with its progress lost (the player gave it up)
inline bool abandon(Log& log, const Book& book, u32 quest) {
    if (quest >= book.count || !active(log, quest)) return false;
    log.quests[quest] = {};
    log.quests[quest].status = Status::Available;
    return true;
}

// Once per tick: fails quests whose time is up
inline Changes step(Log& log, const Book& book, u32 tick) {
    Changes changes;
    for (u32 q = 0; q < book.count; ++q) {
        if (!active(log, q) || !book.quest[q].timeLimit || !log.quests[q].deadline.ready(tick)) continue;
        log.quests[q].status = Status::Failed;
        log.quests[q].deadline = {};
        changes.add(What::Failed, q);
    }
    return changes;
}

} // namespace quest
