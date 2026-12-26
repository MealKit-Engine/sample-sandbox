// Vendored copy of module-health 0.5.0; change it in that repo (tools\module.ps1 update), not here.
// Registers health for module composition (docs/index.md "Designer surface"). Games that call the functions of Health.h
// themselves don't need this file's system.
#include "health/sim/Health.h"

#include "mealkit/core/SystemRegistry.h"

namespace health {
namespace {

using mealkit::f32;
using mealkit::systems::Components;
using mealkit::systems::Context;

enum Event : u32 { kDamaged, kDied, kHealed, kRevived };
enum Action : u32 { kDamage, kHeal, kKill, kRevive, kRespawn };
enum Input : u32 { kMaxHealth, kDamageTaken };

// Points (as written in tables and tuning) to fixed point, clamped to what i32 holds
i32 fixedPoint(f32 points) {
    const f32 v = points * 1000.0f; // const-ok: fixed-point scale
    if (!(v > 0.0f)) return 0;
    return v < 2.0e9f ? static_cast<i32>(v) : 2000000000; // const-ok: i32 limit
}

f32 output(const Health& h, u32) { return fraction(h); } // healthRatio: 0 = dead, 1 = full

void attach(Context& c, Health& h, u32) { init(h, fixedPoint(c.tuningAs<Tuning>().maxHealth)); }

// maxHealth in points (current keeps its share), damageTaken as a multiplier
void input(Health& h, u32 index, f32 value) {
    const i32 fixed = fixedPoint(value + 0.0005f); // const-ok: round to the nearest thousandth
    if (index == kMaxHealth) {
        if (fixed != h.max) setMax(h, fixed, true);
    } else {
        h.taken = fixed;
    }
}

// Revives what the "respawn" action put on a wait
void step(Context& c, Components<Health> all) {
    all.forEach([&](Health& h, u32 slot) {
        if (h.respawn.readyTick == 0 || !respawnReady(h, c.tick)) return;
        revive(h, c.tick, 0, c.tuningAs<Tuning>().spawnProtection.value);
        c.emit(kRevived, slot);
    });
}

// amount: health points for damage and heal, seconds for respawn (0 = the tuned wait)
bool act(Context& c, Health& h, u32 slot, u32 action, f32 amount) {
    const Tuning& t = c.tuningAs<Tuning>();
    switch (action) {
    case kDamage: {
        const i32 dealt = static_cast<i32>(static_cast<mealkit::i64>(fixedPoint(amount)) * h.taken / 1000); // const-ok: fixed-point scale
        const DamageResult result = damage(h, dealt, 0, 0, c.tick);
        if (result == DamageResult::Ignored) return false;
        c.emit(kDamaged, slot);
        if (result == DamageResult::Killed) c.emit(kDied, slot);
        else if (t.hitProtection.value) makeInvulnerable(h, c.tick, t.hitProtection.value);
        return true;
    }
    case kHeal:
        if (heal(h, fixedPoint(amount)) == 0) return false;
        c.emit(kHealed, slot);
        return true;
    case kKill:
        if (!kill(h)) return false;
        c.emit(kDied, slot);
        return true;
    case kRevive:
        if (alive(h)) return false;
        revive(h, c.tick, 0, t.spawnProtection.value);
        c.emit(kRevived, slot);
        return true;
    case kRespawn: {
        if (alive(h)) return false;
        const u32 wait = amount > 0.0f ? mealkit::Ticks::seconds(amount).value : t.respawnDelay.value;
        startRespawn(h, c.tick, wait);
        return true;
    }
    default: return false;
    }
}

} // namespace

MEALKIT_SYSTEM(health, "health") {
    system.component<Health>();
    system.tuningType<Tuning>();
    system.events = {"damaged", "died", "healed", "revived"};
    system.actions = {"damage", "heal", "kill", "revive", "respawn"};
    system.onInit<Health, &attach>();
    system.onStep<Health, &step>();
    system.onAct<Health, &act>();
    system.inputs = {"maxHealth", "damageTaken"};
    system.onInput<Health, &input>();
    system.outputs = {"healthRatio"};
    system.onOutput<Health, &output>();
}

} // namespace health
