// Vendored copy of module-stats 0.2.0; change it in that repo (tools\module.ps1 update), not here.
// One value worked out step by step from its modifiers.
#include "stats/sim/Stats.h"

#include "mealkit/editor/ModuleDemo.h"

#include <algorithm>
#include <vector>

namespace {

using mealkit::f32;
using mealkit::u32;
using stats::ModOp;

struct Item {
    const char* name;
    ModOp op;
    f32 amount; // as people read it: 5, 10 (%), 1.5 (x)
    bool on;
};
std::vector<Item> startItems() {
    return {{"Iron sword", ModOp::Add, 5.0f, true},     {"Ring of strength", ModOp::PercentAdd, 10.0f, true}, {"War banner", ModOp::PercentAdd, 20.0f, true},
            {"Critical hit", ModOp::Multiply, 1.5f, false}, {"Weakened", ModOp::Multiply, 0.5f, false},           {"Disarmed", ModOp::Override, 0.0f, false}};
}
stats::Modifier modifierOf(const Item& i) {
    const f32 fixed = i.op == ModOp::PercentAdd ? i.amount * 10.0f : i.amount * 1000.0f; // 1000 = 1.0
    return stats::mod(0, i.op, static_cast<mealkit::i32>(fixed + (fixed < 0.0f ? -0.5f : 0.5f)));
}

} // namespace

MEALKIT_MODULE_DEMO(stats_demo, "stats", "Put modifiers on an attack value and see each step") {
    static mealkit::editor::ModuleDemo demo;
    static std::vector<Item> items;
    static f32 base = 20.0f, highest = 100.0f;

    demo.begin(window, "A base value and the modifiers on it, always worked out in the same order: add, percent, multiply, replace, then the limits. Whole numbers "
                       "inside (1000 = 1.0), so every machine gets the same result.");
    if (demo.restarted()) items = startItems(), base = 20.0f, highest = 100.0f;

    demo.section("Attack");
    const f32 em = ImGui::GetFontSize();
    ImGui::SetNextItemWidth(em * 14.0f);
    ImGui::SliderFloat("##base", &base, 0.0f, 60.0f, "base %.0f");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(em * 14.0f);
    ImGui::SliderFloat("##highest", &highest, 0.0f, 200.0f, "at most %.0f");

    if (ImGui::BeginTable("##modifiers", 4, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_RowBg)) {
        ImGui::TableSetupColumn("Modifier", ImGuiTableColumnFlags_WidthFixed, em * 12.0f);
        ImGui::TableSetupColumn("What it does", ImGuiTableColumnFlags_WidthFixed, em * 9.0f);
        ImGui::TableSetupColumn("Amount", ImGuiTableColumnFlags_WidthFixed, em * 10.0f);
        ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableHeadersRow();
        for (Item& i : items) {
            ImGui::PushID(i.name);
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            mkkit::checkbox(i.name, &i.on);
            ImGui::TableNextColumn();
            ImGui::AlignTextToFramePadding();
            const char* const does[] = {"adds", "adds percent", "multiplies", "replaces"};
            ImGui::TextUnformatted(does[static_cast<int>(i.op)]);
            ImGui::TableNextColumn();
            ImGui::SetNextItemWidth(-FLT_MIN);
            const char* const format[] = {"%+.0f", "%+.0f %%", "x %.2f", "= %.0f"};
            const f32 low[] = {-20.0f, -90.0f, 0.0f, 0.0f}, high[] = {20.0f, 200.0f, 3.0f, 50.0f};
            const int op = static_cast<int>(i.op);
            ImGui::SliderFloat("##amount", &i.amount, low[op], high[op], format[op]);
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    if (demo.button("Shuffle the list")) std::rotate(items.begin(), items.begin() + 1 + static_cast<long>(ImGui::GetFrameCount() % 5), items.end());

    // The module's own answer for the first 0, 1, 2 ... kinds of modifier
    std::vector<stats::Modifier> mods;
    for (const Item& i : items)
        if (i.on) mods.push_back(modifierOf(i));
    const auto upTo = [&](int kinds, bool limits) {
        std::vector<stats::Modifier> some;
        for (const stats::Modifier& m : mods)
            if (static_cast<int>(m.op) < kinds) some.push_back(m);
        stats::Stats s;
        const mealkit::i32 b = static_cast<mealkit::i32>(base) * stats::kOne;
        if (limits) stats::define(s, 0, b, 0, static_cast<mealkit::i32>(highest) * stats::kOne);
        else stats::define(s, 0, b);
        stats::recompute(s, some.data(), static_cast<u32>(some.size()));
        return stats::toFloat(stats::value(s, 0));
    };
    demo.section("How it is worked out");
    const char* const steps[] = {"base", "add", "percent, summed", "multiply", "replace", "limits: the value"};
    if (ImGui::BeginTable("##steps", 6, ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_BordersInnerV)) {
        for (int k = 0; k < 6; ++k) {
            ImGui::TableNextColumn();
            ImGui::TextDisabled("%s", steps[k]);
        }
        f32 before = 0.0f;
        for (int k = 0; k < 6; ++k) {
            ImGui::TableNextColumn();
            const f32 value = upTo(std::min(k, 4), k == 5);
            if (k == 5 || k == 0 || value != before) ImGui::Text("%.2f", static_cast<double>(value));
            else ImGui::TextDisabled("%.2f", static_cast<double>(value));
            before = value;
        }
        ImGui::EndTable();
    }
    demo.lookFor({{"Ring and banner together", "+10 % and +20 % make +30 %, not 1.1 x 1.2."},
                  {"Shuffle the list", "The value stays: the order things were picked up in doesn't matter."},
                  {"Turn on Disarmed", "It replaces everything before it, as a stun sets speed to 0."}});
    demo.code("MEALKIT_FIELD(stats::Stats, stats, {}, \"Stats\");                 // in your Pawn\n"
              "\n"
              "stats::define(p.stats, kAttack, stats::fromWhole(20), 0, stats::fromWhole(100));\n"
              "const stats::Modifier mods[] = {stats::mod(kAttack, stats::ModOp::Add, 5000), stats::mod(kAttack, stats::ModOp::PercentAdd, 100)};\n"
              "stats::recompute(p.stats, mods, 2);                             // when a modifier comes or goes\n"
              "const i32 attack = stats::value(p.stats, kAttack);              // 1000 = 1.0");
}
