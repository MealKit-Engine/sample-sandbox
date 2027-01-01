// Vendored copy of module-quest 0.2.2; change it in that repo (tools\module.ps1 update), not here.
// Registers quest for module composition (docs/index.md "Designer surface"): each object it is on has its own log
#include "quest/sim/QuestSystem.h"

#include "mealkit/core/Hash.h"
#include "mealkit/core/SystemRegistry.h"
#include "mealkit/core/TextFormat.h"

namespace quest {
namespace {

using mealkit::f32;
using mealkit::systems::Components;
using mealkit::systems::Context;
using mealkit::systems::FileNames;
using mealkit::systems::kNoObject;
using mealkit::systems::SourceFile;

inline constexpr mealkit::text::Format kFormat{"quest", 1};

enum Event : u32 { kStarted, kObjectiveDone, kCompleted, kFailed };
enum Action : u32 { kStart, kCount, kFail, kAbandon };

bool read(Files& out, const std::vector<SourceFile>& files, FileNames& names, std::vector<std::string>& errors) {
    const size_t before = errors.size();
    for (const SourceFile& f : files) {
        std::vector<mealkit::text::Block> blocks;
        mealkit::text::readBlocks(f.text, kFormat, f.asset, "quest", blocks, errors);
        for (const mealkit::text::Block& b : blocks) {
            const std::string where = f.asset + "(" + std::to_string(b.line) + "): ";
            if (b.name.find('.') != std::string::npos) errors.push_back(where + "'" + b.name + "': a quest's name has no dots");
            if (out.table.find(b.name) != mealkit::kNoRow) {
                errors.push_back(where + "another file has a quest '" + b.name + "' too");
                continue;
            }
            QuestRow row;
            std::string warnings;
            mealkit::reflect::fromText(mealkit::reflect::typeOf<QuestRow>(), &row, b.fields, &warnings);
            if (!warnings.empty()) errors.push_back(where + warnings);
            out.table.ids.push_back(b.name);
            out.table.rows.push_back(std::move(row));
        }
    }
    compile(out.table, out.book, errors); // a broken set leaves the book empty: no quests
    mealkit::Hasher h;
    for (u32 q = 0; q < out.table.size(); ++q) {
        const std::string& id = out.table.id(q);
        h.bytes(id.data(), id.size() + 1);
        out.names.push_back(id);
        names.with.push_back(id);
        names.events.push_back(id);
        for (u32 o = 0; o < kMaxObjectives; ++o) {
            out.names.push_back(id + "." + std::to_string(o + 1));
            if (!out.table[q].objective[o].count) continue;
            names.with.push_back(out.names.back());
            names.events.push_back(out.names.back());
        }
    }
    out.numbering = static_cast<u32>(h.value ^ (h.value >> 32));
    return errors.size() == before;
}

void report(Context& c, u32 slot, const Files& files, const Changes& changes) {
    for (const Change& change : changes) {
        const auto tell = [&](u32 event, const std::string& name) { c.emit(event, slot, kNoObject, 1.0f, name.c_str()); };
        switch (change.what) {
        case What::Started: tell(kStarted, files.name(change.quest)); break;
        case What::ObjectiveDone: tell(kObjectiveDone, files.name(change.quest, change.objective)); break;
        case What::Completed: tell(kCompleted, files.name(change.quest)); break;
        case What::Failed: tell(kFailed, files.name(change.quest)); break;
        case What::Unlocked:
        case What::Progress: break;
        }
    }
}

void attach(Context& c, Quests& q, u32 slot) {
    const Files& files = c.dataAs<Files>();
    q.files = files.numbering;
    report(c, slot, files, reset(q.log, files.book, c.tick));
}

// Quests added, removed or renamed while the match runs (solo play) are numbered differently: the log starts over
void follow(Context& c, Quests& q, u32 slot) {
    if (q.files != c.dataAs<Files>().numbering) attach(c, q, slot);
}

void stepAll(Context& c, Components<Quests> all) {
    const Files& files = c.dataAs<Files>();
    all.forEach([&](Quests& q, u32 slot) {
        follow(c, q, slot);
        report(c, slot, files, step(q.log, files.book, c.tick));
    });
}

// Context::name says which: "gather_wood", or "gather_wood.2" for the second objective (count: the first one without a number)
bool act(Context& c, Quests& q, u32 slot, u32 action, f32 amount) {
    const Files& files = c.dataAs<Files>();
    follow(c, q, slot);
    if (!c.name) return false;
    std::string_view name = c.name;
    u32 objective = 0;
    if (const size_t dot = name.find('.'); dot != std::string_view::npos) {
        if (action != kCount || name.size() != dot + 2 || name[dot + 1] < '1' || name[dot + 1] > '0' + static_cast<char>(kMaxObjectives)) return false;
        objective = static_cast<u32>(name[dot + 1] - '1');
        name = name.substr(0, dot);
    }
    const u32 quest = files.table.find(name);
    if (quest >= files.book.count) return false;
    Changes changes;
    switch (action) {
    case kStart: changes = start(q.log, files.book, quest, c.tick); break;
    case kCount:
        if (!(amount >= 1.0f && amount < 1e9f)) return false; // const-ok: above any count, below u32
        changes = count(q.log, files.book, quest, objective, static_cast<u32>(amount), c.tick);
        break;
    case kFail: changes = fail(q.log, files.book, quest); break;
    case kAbandon: return abandon(q.log, files.book, quest);
    default: return false;
    }
    report(c, slot, files, changes);
    return static_cast<bool>(changes);
}

} // namespace

MEALKIT_SYSTEM(quest, "quest") {
    system.component<Quests>();
    system.files<Files, &read>("quest", ".quest");
    system.events = {"started", "objectiveDone", "completed", "failed"};
    system.actions = {"start", "count", "fail", "abandon"};
    system.named = {"start", "count", "fail", "abandon"};
    system.onInit<Quests, &attach>();
    system.onStep<Quests, &stepAll>();
    system.onAct<Quests, &act>();
}

} // namespace quest
