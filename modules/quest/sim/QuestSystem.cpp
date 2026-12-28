// Vendored copy of module-quest 0.1.0; change it in that repo (tools\module.ps1 update), not here.
// Registers quest for module composition (docs/index.md "Designer surface"): each object it is on has its own log
#include "quest/sim/QuestSystem.h"

#include "mealkit/core/SystemRegistry.h"

namespace quest {
namespace {

using mealkit::f32;
using mealkit::systems::Components;
using mealkit::systems::Context;

// The numbered ones are reported with the general one, for flow rows about one quest
enum Event : u32 { kStarted, kObjectiveDone, kCompleted, kFailed, kCompleted1, kFailed1 = kCompleted1 + kComposedQuests };
enum Action : u32 { kCount1, kCount2, kCount3, kCount4, kStart, kFail, kAbandon };

void report(Context& c, u32 slot, const Changes& changes) {
    for (const Change& change : changes) {
        switch (change.what) {
        case What::Started: c.emit(kStarted, slot); break;
        case What::ObjectiveDone: c.emit(kObjectiveDone, slot); break;
        case What::Completed:
            c.emit(kCompleted, slot);
            c.emit(kCompleted1 + change.quest, slot);
            break;
        case What::Failed:
            c.emit(kFailed, slot);
            c.emit(kFailed1 + change.quest, slot);
            break;
        case What::Unlocked:
        case What::Progress: break;
        }
    }
}

void attach(Context& c, Log& log, u32 slot) { report(c, slot, reset(log, bookOf(c.tuningAs<Tuning>()), c.tick)); }

void step(Context& c, Components<Log> all) {
    const Book book = bookOf(c.tuningAs<Tuning>());
    all.forEach([&](Log& log, u32 slot) { report(c, slot, quest::step(log, book, c.tick)); });
}

// The amount is the quest's number (1 to 4)
bool act(Context& c, Log& log, u32 slot, u32 action, f32 amount) {
    if (!(amount >= 1.0f && amount < static_cast<f32>(kComposedQuests + 1))) return false;
    const u32 q = static_cast<u32>(amount) - 1;
    const Book book = bookOf(c.tuningAs<Tuning>());
    if (action == kAbandon) return abandon(log, book, q);
    const Changes changes = action == kStart  ? start(log, book, q, c.tick)
                            : action == kFail ? fail(log, book, q)
                                              : count(log, book, q, action - kCount1, 1, c.tick);
    report(c, slot, changes);
    return static_cast<bool>(changes);
}

} // namespace

MEALKIT_SYSTEM(quest, "quest") {
    system.component<Log>();
    system.tuningType<Tuning>();
    system.events = {"started", "objectiveDone", "completed", "failed", "completed1", "completed2", "completed3", "completed4",
                     "failed1", "failed2", "failed3", "failed4"};
    system.actions = {"count1", "count2", "count3", "count4", "start", "fail", "abandon"};
    system.onInit<Log, &attach>();
    system.onStep<Log, &step>();
    system.onAct<Log, &act>();
}

} // namespace quest
