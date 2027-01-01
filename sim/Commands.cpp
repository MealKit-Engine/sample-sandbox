// Confirmed command processing: at the very start of World::step(), this tick's commands in player index → send order.
#include "sim/Commands.h"
#include "sim/Systems.h"

#include "dialogue/sim/DialogueSystem.h" // source module modules/dialogue
#include "mealkit/sim/Commands.h"

#include <algorithm>

namespace sandbox {

void applyCommands(World& world, const mealkit::session::TickInputs& inputs) {
    mealkit::sim::forEachCommand(inputs, [&](const mealkit::sim::Command& c) {
        if (mealkit::sim::Presence p; mealkit::sim::readPresence(c, p)) {
            setPresence(world, p);
            return;
        }
        if (dialogue::DialogueInput in; c.read(in)) { // someone pressed next or a choice in the dialogue box
            dialogue::input(world.systems, world.state.parts, in, world.state.tick);
            return;
        }
        if (DebugShockwave d; c.read(d)) {
            const Pawn* pawn = playerPawn(world.state, c.player);
            if (!pawn) return;
            const u32 pushes = std::min(d.pushes, kMaxShockwavePushes);
            for (u32 i = 0; i < pushes; ++i) {
                pushProps(world, pawn->position);
                pushCars(world, pawn->position);
            }
            const Controller* controller = world.state.controllers.get(world.state.slots[c.player].controller);
            world.events.push(makeEvent(EventKind::Push, c.player, pawn->position, world.tuning.pushRadius, controller->pawn));
        }
    });
}

} // namespace sandbox
