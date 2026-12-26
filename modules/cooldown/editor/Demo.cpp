// Vendored copy of module-cooldown 0.3.0; change it in that repo (tools\module.ps1 update), not here.
// Three skills on the module's real functions: using them, being refused, and becoming ready again.
#include "cooldown/sim/Cooldown.h"
#include "cooldown/view/CooldownView.h"

#include "mealkit/editor/ModuleDemo.h"

namespace {

using mealkit::f32;
using mealkit::u32;

struct Skill {
    const char* name;
    f32 seconds; // the game keeps this in its tuning
    cooldown::Cooldown state;
};

} // namespace

MEALKIT_MODULE_DEMO(cooldown_demo, "cooldown", "Use three skills and watch them come back") {
    static mealkit::editor::ModuleDemo demo = mealkit::editor::ModuleDemo::atGameRate();
    static Skill skills[] = {{"Push", 0.5f, {}}, {"Fireball", 3.0f, {}}, {"Meteor", 8.0f, {}}};
    static bool keepPressing = false;

    const u32 steps = demo.begin(window, "Counts ticks until an action may be used again. It stores the tick the wait ends, so nothing counts down and every "
                                         "player's machine agrees.");
    if (demo.restarted())
        for (Skill& s : skills) cooldown::reset(s.state), cooldown::tryUse(s.state, 0, mealkit::Ticks::seconds(s.seconds).value);

    const auto use = [&](Skill& s, bool pressed) {
        if (cooldown::tryUse(s.state, demo.tick(), mealkit::Ticks::seconds(s.seconds).value)) demo.event("%s: used, ready again at tick %u", s.name, s.state.timer.readyTick);
        else if (pressed) demo.event("%s: refused, %u ticks left", s.name, cooldown::remaining(s.state, demo.tick()));
    };
    for (u32 i = 0; i < steps; ++i) {
        const u32 tick = demo.nextTick();
        for (Skill& s : skills) {
            if (s.state.length > 0 && s.state.timer.readyTick == tick) demo.event("%s: ready", s.name);
            if (keepPressing) use(s, false);
        }
    }

    demo.section("Skills");
    const f32 em = ImGui::GetFontSize();
    if (ImGui::BeginTable("##skills", 4, ImGuiTableFlags_SizingFixedFit)) {
        ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, em * 7.0f);
        ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, em * 10.0f);
        ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, em * 5.0f);
        for (Skill& s : skills) {
            ImGui::PushID(s.name);
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            if (demo.button(s.name, -FLT_MIN)) use(s, true);
            ImGui::TableNextColumn();
            char text[32];
            if (cooldown::ready(s.state, demo.tick())) std::snprintf(text, sizeof(text), "ready");
            else std::snprintf(text, sizeof(text), "%.1f s", static_cast<double>(cooldown::secondsLeft(s.state, demo.tick())));
            demo.bar(cooldown::readiness(s.state, demo.tick()), text);
            ImGui::TableNextColumn();
            ImGui::SetNextItemWidth(-FLT_MIN);
            ImGui::SliderFloat("##length", &s.seconds, 0.1f, 10.0f, "waits %.1f s", ImGuiSliderFlags_AlwaysClamp);
            ImGui::TableNextColumn();
            if (demo.button("Reset")) cooldown::reset(s.state);
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    mkkit::checkbox("Keep pressing all of them", &keepPressing);
    demo.lookFor({{"Press Meteor twice", "The second press is refused and says how long is left."},
                  {"Change a wait while its bar fills", "The one running keeps its length; the next use takes the new one."},
                  {"Reset", "Ready at once: a respawn, or an item that restores skills."}});
    demo.events();
    demo.code("MEALKIT_FIELD(cooldown::Cooldown, push, {}, \"Push cooldown\");   // in your Pawn\n"
              "\n"
              "if (intent.push && cooldown::tryUse(p.push, world.state.tick, t.pushCooldown.value)) { /* push */ }\n"
              "\n"
              "vm.pushReady = cooldown::readiness(pawn->push, state.tick);     // view: fills modules/cooldown/ui/cooldown_bar.ui");
}
