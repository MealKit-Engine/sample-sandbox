// Quests (source module modules/quest): every player has their own log. The texts and numbers are rows of assets/tables/quests.table; this
// file says which deed counts for which row and objective, and what finishing a quest gives.
#include "sim/Systems.h"

namespace sandbox {
namespace {

struct Counts {
    Deed deed;
    const char* quest; // row name. A table without it: the deed counts for nothing
    u32 objective;
};
constexpr Counts kCounts[] = {
    {Deed::EnterCar, "take_a_drive", 0},
    {Deed::DriveMeters, "take_a_drive", 1},
    {Deed::JumpCar, "big_air", 0},
};

void tell(World& world, u32 slot, const quest::Changes& changes) {
    const Pawn* pawn = playerPawn(world.state, slot);
    const Vec3 at = pawn ? pawn->position : Vec3{};
    for (const quest::Change& c : changes) {
        if (c.what == quest::What::ObjectiveDone) world.events.push(makeEvent(EventKind::QuestStep, static_cast<u8>(slot), at, 0.0f));
        if (c.what != quest::What::Completed) continue;
        world.events.push(makeEvent(EventKind::QuestDone, static_cast<u8>(slot), at, 0.0f));
        if (pawn && world.tuning.questEffect)
            world.systems.act(world.state.parts, "Pawn", world.state.controllers.get(world.state.slots[slot].controller)->pawn, "effects", "apply",
                              static_cast<f32>(world.tuning.questEffect), world.state.tick);
    }
}

} // namespace

void startQuests(World& world, u32 slot) {
    PlayerSlot& player = world.state.slots[slot];
    player.quests = {};
    player.driven = 0.0f;
    quest::reset(player.quests, world.quests, world.state.tick); // nothing to tell: the tracker shows what started
}

void countDeed(World& world, u32 slot, Deed deed, u32 amount) {
    for (const Counts& c : kCounts) {
        if (c.deed != deed) continue;
        const u32 row = world.questRows.find(c.quest);
        if (row < world.quests.count) tell(world, slot, quest::count(world.state.slots[slot].quests, world.quests, row, c.objective, amount, world.state.tick));
    }
}

void stepQuests(World& world) {
    if (!matchPlaying(world)) return;
    for (u32 i = 0; i < world.state.playerCount; ++i)
        if (world.state.slots[i].connected) tell(world, i, quest::step(world.state.slots[i].quests, world.quests, world.state.tick));
}

} // namespace sandbox
