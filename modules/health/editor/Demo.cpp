// Vendored copy of module-health 0.5.0; change it in that repo (tools\module.ps1 update), not here.
// Targets with health, and attacks of three shapes aimed with the mouse.
#include "health/sim/Health.h"
#include "health/sim/Hit.h"

#include "mealkit/editor/ModuleDemo.h"

#include <cmath>

namespace {

using mealkit::f32;
using mealkit::u32;
using mealkit::Vec3;

constexpr u32 kTargets = 5;
constexpr f32 kMeters = 24.0f; // the canvas is this wide
constexpr f32 kRadius = 0.8f;
constexpr Vec3 kPlaces[kTargets] = {{9, 0, 3}, {12, 0, 5.5f}, {16, 0, 5.5f}, {19, 0, 3}, {14, 0, 9}};
constexpr Vec3 kAttacker{3, 0, 5.5f};

health::Shape attackShape(int kind, Vec3 aim) {
    if (kind == 0) return health::sphere(aim, 2.5f);
    const Vec3 to = aim - kAttacker;
    const f32 length = std::sqrt(mealkit::lengthSq(to));
    const Vec3 direction = length > 0.001f ? to * (1.0f / length) : Vec3{1, 0, 0};
    return kind == 1 ? health::capsule(kAttacker, kAttacker + direction * 8.0f, 1.0f) : health::ray(kAttacker, direction, kMeters);
}

} // namespace

MEALKIT_MODULE_DEMO(health_demo, "health", "Attack targets with a blast, a sweep and a shot") {
    static mealkit::editor::ModuleDemo demo = mealkit::editor::ModuleDemo::atGameRate();
    static health::Health target[kTargets];
    static int kind = 0;
    static f32 damage = 35.0f, hitProtection = 0.0f, respawnDelay = 3.0f, spawnProtection = 1.0f;
    static Vec3 aim{12, 0, 5};

    const u32 steps = demo.begin(window, "Hit points, damage, healing, protection and respawn waits, and the shapes that decide who an attack touches.");
    if (demo.restarted())
        for (health::Health& h : target) health::init(h, 100 * 1000); // 1000 = 1 point
    for (u32 i = 0; i < steps; ++i) {
        const u32 tick = demo.nextTick();
        for (u32 t = 0; t < kTargets; ++t)
            if (health::respawnReady(target[t], tick)) {
                health::revive(target[t], tick, 0, mealkit::Ticks::seconds(spawnProtection).value);
                demo.event("target %u is back, protected for %.1f s", t + 1, static_cast<double>(spawnProtection));
            }
    }

    // ---- The field: point with the mouse, click to attack
    demo.beginMain();
    const f32 px = ImGui::GetContentRegionAvail().x / kMeters;
    const auto c = demo.canvas("##field", 0.0f, px * 11.0f);
    if (c.hovered) aim = {c.mouse.x / px, 0, c.mouse.y / px};
    const health::Shape attack = attackShape(kind, aim);
    health::Target shapes[kTargets];
    for (u32 t = 0; t < kTargets; ++t) shapes[t] = {t + 1, health::sphere(kPlaces[t], kRadius)};
    health::HitList hits;
    if (kind == 2) { // a shot stops at the first one
        health::HitEntry first;
        if (health::first(attack, shapes, kTargets, 0, first)) hits.hit[hits.count++] = first;
    } else {
        health::collect(attack, shapes, kTargets, 0, hits);
    }
    if (c.clicked)
        for (u32 i = 0; i < hits.count; ++i) {
            health::Health& h = target[hits.hit[i].id - 1];
            const health::DamageResult result = health::damage(h, static_cast<mealkit::i32>(damage * 1000.0f), 1, 0, demo.tick());
            if (result == health::DamageResult::Killed) health::startRespawn(h, demo.tick(), mealkit::Ticks::seconds(respawnDelay).value);
            else if (result == health::DamageResult::Hit && hitProtection > 0.0f) health::makeInvulnerable(h, demo.tick(), mealkit::Ticks::seconds(hitProtection).value);
            demo.event("target %u: %s", hits.hit[i].id, result == health::DamageResult::Killed ? "killed" : result == health::DamageResult::Hit ? "hit" : "ignored (dead or protected)");
        }

    const auto at = [&](Vec3 p) { return c(p.x * px, p.z * px); };
    const ImU32 text = ImGui::GetColorU32(ImGuiCol_Text), dim = ImGui::GetColorU32(ImGuiCol_TextDisabled);
    const ImU32 reach = ImGui::GetColorU32(ImGuiCol_HeaderActive, 0.35f), line = ImGui::GetColorU32(ImGuiCol_HeaderActive);
    if (kind == 2) {
        const Vec3 end = hits.count ? attack.a + (attack.b - attack.a) * hits.hit[0].along : attack.b;
        c.draw->AddLine(at(attack.a), at(end), line, 2.0f);
    } else {
        c.draw->AddLine(at(attack.a), at(attack.b), reach, attack.radius * 2.0f * px);
        c.draw->AddCircle(at(attack.b), attack.radius * px, line);
        c.draw->AddCircleFilled(at(attack.b), attack.radius * px, reach);
    }
    c.draw->AddCircleFilled(at(kAttacker), px * 0.6f, text);
    for (u32 t = 0; t < kTargets; ++t) {
        const health::Health& h = target[t];
        const ImVec2 p = at(kPlaces[t]);
        bool touched = false;
        for (u32 i = 0; i < hits.count; ++i) touched |= hits.hit[i].id == t + 1;
        c.draw->AddCircleFilled(p, kRadius * px, health::alive(h) ? IM_COL32(196, 84, 72, 255) : demo.solid());
        if (touched) c.draw->AddCircle(p, kRadius * px + 2.0f, text, 0, 2.0f);
        if (health::invulnerable(h, demo.tick())) c.draw->AddCircle(p, kRadius * px + 6.0f, IM_COL32(110, 190, 250, 255), 0, 2.0f);
        const ImVec2 bar(p.x - px, p.y + (kRadius + 0.35f) * px);
        c.draw->AddRectFilled(bar, ImVec2(bar.x + 2.0f * px, bar.y + 5.0f), dim);
        c.draw->AddRectFilled(bar, ImVec2(bar.x + 2.0f * px * health::fraction(h), bar.y + 5.0f), IM_COL32(110, 200, 120, 255));
        char label[32];
        if (health::alive(h)) std::snprintf(label, sizeof(label), "%u", t + 1);
        else std::snprintf(label, sizeof(label), "%.1f", static_cast<double>(mealkit::Ticks{health::respawnRemaining(h, demo.tick())}.toSeconds()));
        const ImVec2 size = ImGui::CalcTextSize(label);
        c.draw->AddText(ImVec2(p.x - size.x * 0.5f, p.y - size.y * 0.5f), text, label);
    }
    demo.endCanvas(c);
    demo.endMain();

    demo.beginSide();
    demo.section("Attack");
    demo.choice("Blast (sphere)", &kind, 0);
    demo.choice("Sweep (capsule)", &kind, 1);
    demo.choice("Shot (ray)", &kind, 2);
    ImGui::PushItemWidth(-FLT_MIN);
    ImGui::SliderFloat("##damage", &damage, 1.0f, 120.0f, "%.0f damage");
    demo.section("Settings");
    ImGui::SliderFloat("##hitprotection", &hitProtection, 0.0f, 3.0f, "protected %.1f s after a hit");
    ImGui::SliderFloat("##respawn", &respawnDelay, 0.0f, 10.0f, "back after %.1f s");
    ImGui::SliderFloat("##spawnprotection", &spawnProtection, 0.0f, 5.0f, "protected %.1f s when back");
    ImGui::PopItemWidth();
    if (demo.button("Heal everyone by 20"))
        for (u32 t = 0; t < kTargets; ++t)
            if (const mealkit::i32 got = health::heal(target[t], 20 * 1000)) demo.event("target %u: healed %d", t + 1, got / 1000);
    demo.endSide();

    demo.lookFor({{"Point with the mouse, click to attack", "Ringed targets are the ones it would touch. A shot stops at the nearest."},
                  {"Kill one, then heal", "Healing doesn't revive; the number on it is the wait until it's back."},
                  {"Attack one that just came back (blue ring)", "Ignored until the protection ends."}});
    demo.events();
    demo.code("MEALKIT_FIELD(health::Health, health, {}, \"Health\");            // in your Pawn, health::init at spawn\n"
              "\n"
              "health::HitList hits;                                          // targets in id order, so every peer gets the same list\n"
              "health::collect(health::sphere(center, t.blastRadius), targets, count, attackerId, hits);\n"
              "for (u32 i = 0; i < hits.count; ++i)\n"
              "    if (health::damage(pawnOf(hits.hit[i].id).health, t.blastDamage, attackerId, kBlast, tick) == health::DamageResult::Killed) { ... }");
}
