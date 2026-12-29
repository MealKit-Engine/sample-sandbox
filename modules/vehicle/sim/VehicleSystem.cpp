// Vendored copy of module-vehicle 0.2.0; change it in that repo (tools\module.ps1 update), not here.
// Registers vehicle for module composition (docs/index.md "Designer surface")
#include "vehicle/sim/VehicleSystem.h"

#include "mealkit/core/SystemRegistry.h"

namespace vehicle {
namespace {

using mealkit::systems::Components;
using mealkit::systems::Context;
using mealkit::systems::kNoObject;

enum Event : u32 { kLanded, kDrift, kDriftEnd, kRecovered };
enum Action : u32 { kBoost, kStopBoost };

f32 seconds(u32 ticks) { return mealkit::Ticks{ticks}.toSeconds(); }

void step(Context& c, Components<Rules> all) {
    const RulesTuning& t = c.tuningAs<RulesTuning>();
    all.forEach([&](Rules& r, u32 slot) {
        if (r.landedAfter && r.landedAfter >= t.minJump.value) c.emit(kLanded, slot, kNoObject, seconds(r.landedAfter));
        if (r.recovered) c.emit(kRecovered, slot);
        r.landedAfter = 0;
        r.recovered = false;
        const bool counts = r.driftTicks >= t.minDrift.value && r.driftTicks > 0;
        if (r.sliding && detail::absolute(r.speed) >= t.driftSpeed) {
            ++r.driftTicks;
            if (!counts && r.driftTicks >= t.minDrift.value) c.emit(kDrift, slot);
        } else {
            if (counts) c.emit(kDriftEnd, slot, kNoObject, seconds(r.driftTicks));
            r.driftTicks = 0;
        }
        if (r.power != 0.0f && !r.powerStays && r.powerEnd.ready(c.tick)) r.power = 0.0f;
    });
}

bool act(Context& c, Rules& r, u32, u32 action, f32 amount) {
    if (action == kStopBoost) {
        const bool had = r.power != 0.0f;
        r.power = 0.0f;
        r.powerStays = false;
        return had;
    }
    r.power = detail::clamp(amount / 100.0f, -1.0f, 9.0f); // const-ok: percent, within what powered() takes
    r.powerStays = c.duration == 0;
    if (c.duration) r.powerEnd.start(c.tick, c.duration);
    return true;
}

f32 output(const Rules& r, u32 index) { return index == 0 ? 1.0f + r.power : r.speed; }

} // namespace

MEALKIT_SYSTEM(vehicle, "vehicle") {
    system.component<Rules>();
    system.tuningType<RulesTuning>();
    system.events = {"landed", "drift", "driftEnd", "recovered"};
    system.actions = {"boost", "stopBoost"};
    system.outputs = {"enginePower", "carSpeed"};
    system.onStep<Rules, &step>();
    system.onAct<Rules, &act>();
    system.onOutput<Rules, &output>();
}

} // namespace vehicle
