// Vendored copy of module-cooldown 0.3.0; change it in that repo (tools\module.ps1 update), not here.
// Registers cooldown for module composition (docs/index.md "Designer surface")
#include "cooldown/sim/Cooldown.h"

#include "mealkit/core/SystemRegistry.h"

namespace cooldown {
namespace {

using mealkit::f32;
using mealkit::systems::Components;
using mealkit::systems::Context;

enum Event : u32 { kUsed, kReady };
enum Action : u32 { kUse, kReset };

// "ready" is reported on the tick the wait ends
void step(Context& c, Components<Cooldown> all) {
    all.forEach([&](Cooldown& cd, u32 slot) {
        if (cd.length > 0 && cd.timer.readyTick == c.tick) c.emit(kReady, slot);
    });
}

bool act(Context& c, Cooldown& cd, u32 slot, u32 action, f32) {
    switch (action) {
    case kUse:
        if (!tryUse(cd, c.tick, c.tuningAs<Tuning>().length.value)) return false;
        c.emit(kUsed, slot);
        return true;
    case kReset: reset(cd); return true;
    default: return false;
    }
}

} // namespace

MEALKIT_SYSTEM(cooldown, "cooldown") {
    system.component<Cooldown>();
    system.tuningType<Tuning>();
    system.events = {"used", "ready"};
    system.actions = {"use", "reset"};
    system.onStep<Cooldown, &step>();
    system.onAct<Cooldown, &act>();
}

} // namespace cooldown
