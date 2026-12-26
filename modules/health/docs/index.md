# Health

Hit points, damage, healing, invulnerability and death with a respawn wait. Part of the combat set (`tags`, `stats`, `effects`, `health`).
- Version 0.5.0, engine 0.9, no required modules
- State: `health::Health`
- Simulation: `sim/Health.h` (state, damage), `sim/Hit.h` (hit queries), screen: `view/HealthView.h`
- UI: `modules/health/ui/health_bar.ui` (bind `healthRatio`, `health::ratio`), `modules/health/ui/damage_number.ui` (bind `damageText`)

## In the editor

[Modules] > health > **Demo**, once the project's game code is built. Attack five targets with a sphere, a capsule or a ray. The shape and the targets it would touch are drawn; death, the wait and the protection after it follow. The window ends with the code a game needs for it.

![The health demo](images/demo.png)

## Designer surface

System `health`. Registered for module composition (engine docs/MODULES.md "Registered systems"); In a composition the engine runs it (the `combat` kit wires it to `effects`); a game can also call the functions below itself.

| | |
|---|---|
| Attaches to | any object |
| Numbers | `maxHealth`, `hitProtection`, `respawnDelay`, `spawnProtection` (`health::Tuning`) |
| Rows | none |
| Scene objects | none (no damage or heal zones yet) |
| Events | `damaged`, `died`, `healed`, `revived` |
| Actions | `damage`, `heal` (amount: points), `kill`, `revive`, `respawn` (amount: seconds, 0 = tuned) |
| Inputs | `maxHealth` (current keeps its share), `damageTaken` (multiplier) |
| Outputs | `healthRatio` (0: dead, 1: full); game rules and the view read it with `parts.value(kind, slot, "healthRatio", 1.0f)` |
| UI bindings | `healthRatio`, `damageText` |
| Rule conditions and effects | none yet |

## Adding

```
tools\module.ps1 add -Project <your project> health
```

```cpp
MEALKIT_FIELD(health::Health, health, {}, "Health");

health::init(pawn.health, stats::value(pawn.stats, kMaxHealth));
switch (health::damage(pawn.health, amount, attackerId, kBullet, tick)) {
case health::DamageResult::Killed:
    health::startRespawn(pawn.health, tick, respawnTicks); // then remove the Pawn
    break;
default: break;
}
if (health::respawnReady(pawn.health, tick)) health::revive(pawn.health, tick, 0, spawnProtectTicks);
```

## Hit queries

`sim/Hit.h` decides who an attack touches from shapes you pass in (no physics needed, no `sqrt`, so the result is bit-identical on every peer). A shape is a segment with a radius: `sphere(center, r)`, `capsule(bottom, top, r)`, `ray(origin, dir, length)` (radius 0).

```cpp
health::Target targets[kMax];             // fill in Pool id order: {pawn slot id, health::capsule(feet, head, 0.4f)}
health::HitList hits;
health::collect(health::sphere(fistPos, 0.8f), targets, n, attackerId, hits); // melee/area: all touched, in list order
health::HitEntry e;
if (health::first(health::ray(muzzle, dir, 60.0f), targets, n, attackerId, e)) // hitscan: nearest along the ray
    health::damage(pawnOf(e.id).health, 25000, attackerId, kBullet, tick);
```

Walls are not considered: for line-of-sight use `PhysicsWorld::castRay` first and shorten the ray to its hit distance.

## Rules

- Values are fixed-point integers (1000 = 1.0), the same scale as `stats`, so max health can come from a stat.
- Damage is ignored while dead, invulnerable, or `amount <= 0`. `Killed` is returned once, on the hit that brings health to 0.
- Healing never revives and never passes max. `setMax(h, max, keepFraction)` follows a changed max stat.
- Everything counts in ticks, so it behaves the same at any frame rate.

## Reference

| Function | What it does |
|---|---|
| `init`, `revive` | Full health / back to life with spawn protection |
| `damage`, `heal`, `kill` | Changing health |
| `setMax`, `makeInvulnerable` | Max health, protection |
| `startRespawn`, `respawnReady`, `respawnRemaining` | Respawn wait |
| `alive`, `invulnerable`, `fraction` | Queries (`fraction` is for the view) |
| `collect`, `first`, `overlap` (`Hit.h`) | Hit queries |
| `ratio`, `low`, `points` (`HealthView.h`) | View values |

## Version history

- 0.5.0: output `healthRatio` of the registered system
- 0.4.0: demo in the editor (`editor/`)
- 0.3.0: registered system `health` and `health::Tuning` (needs an engine with `mealkit/core/SystemRegistry.h`)
