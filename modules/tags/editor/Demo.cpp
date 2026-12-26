// Vendored copy of module-tags 0.2.0; change it in that repo (tools\module.ps1 update), not here.
// Tags granted by several sources, and the questions a game asks about them.
#include "tags/sim/Tags.h"

#include "mealkit/editor/ModuleDemo.h"

namespace {

using mealkit::u16;
using mealkit::u32;

constexpr const char* kNames[] = {"State.Stunned.Frozen", "State.Stunned.Shocked", "State.Rooted", "Buff.Haste", "Element.Fire"};
struct Source {
    const char* what;
    const char* tag;
    bool on;
};

} // namespace

MEALKIT_MODULE_DEMO(tags_demo, "tags", "Freeze, root and burn a character and see what it may still do") {
    static mealkit::editor::ModuleDemo demo;
    static tags::Registry registry;
    static tags::TagCounts character;
    static Source sources[] = {{"Ice spell", "State.Stunned.Frozen", true},   {"Ice trap", "State.Stunned.Frozen", false}, {"Lightning", "State.Stunned.Shocked", false},
                               {"Vines", "State.Rooted", false},              {"Potion of haste", "Buff.Haste", false},    {"Torch", "Element.Fire", true}};

    demo.begin(window, "Names in a tree, like State.Stunned.Frozen, turned into small numbers when the match starts. A question about a branch is answered by everything "
                       "under it, so code asks \"stunned?\" and not \"frozen or shocked or ...?\".");
    if (demo.restarted()) {
        registry.build(kNames, static_cast<u32>(std::size(kNames)));
        tags::clear(character);
        for (Source& s : sources)
            if (s.on) tags::add(character, registry, registry.find(s.tag));
    }

    demo.beginMain();
    demo.section("On the character now");
    if (ImGui::BeginTable("##tags", 3, ImGuiTableFlags_RowBg)) {
        ImGui::TableSetupColumn("Tag", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("Number", ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableSetupColumn("Sources", ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableHeadersRow();
        for (u16 id = 1; id <= registry.count(); ++id) {
            int depth = 0;
            for (u16 p = registry.parent(id); p != tags::kNone; p = registry.parent(p)) ++depth;
            const bool has = tags::has(character, id);
            const char* const dot = std::strrchr(registry.name(id), '.');
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::Dummy(ImVec2(ImGui::GetFontSize() * 1.4f * static_cast<mealkit::f32>(depth), 0.0f));
            ImGui::SameLine(0.0f, 0.0f);
            if (has) ImGui::TextUnformatted(dot ? dot + 1 : registry.name(id));
            else ImGui::TextDisabled("%s", dot ? dot + 1 : registry.name(id));
            ImGui::TableNextColumn();
            ImGui::TextDisabled("%u", id);
            ImGui::TableNextColumn();
            if (has) ImGui::Text("%u", character.count[id]);
            else ImGui::TextDisabled("-");
        }
        ImGui::EndTable();
    }
    demo.endMain();

    demo.beginSide();
    demo.section("What acts on it");
    for (Source& s : sources) {
        if (!mkkit::checkbox(s.what, &s.on)) continue;
        if (s.on) tags::add(character, registry, registry.find(s.tag));
        else tags::remove(character, registry, registry.find(s.tag));
        demo.event("%s: %s %s", s.what, s.on ? "grants" : "takes back", s.tag);
    }
    demo.section("What the game asks");
    const u16 stunned = registry.find("State.Stunned"), rooted = registry.find("State.Rooted"), fire = registry.find("Element.Fire");
    const u16 noMove[] = {stunned, rooted}, noCast[] = {stunned};
    const auto answer = [](const char* question, bool yes) {
        ImGui::TextUnformatted(question);
        ImGui::SameLine();
        if (yes) ImGui::TextUnformatted("yes");
        else ImGui::TextDisabled("no");
    };
    answer("May it walk?", tags::allows(character, nullptr, 0, noMove, 2));
    answer("May it light a fire arrow?", tags::allows(character, &fire, 1, noCast, 1));
    demo.endSide();

    demo.lookFor({{"Turn on the ice trap too, then turn the spell off", "Still frozen: the count of sources goes down, the tag stays until the last one ends."},
                  {"Swap ice for lightning", "Another tag, the same answer: both are under State.Stunned."},
                  {"Fire arrow", "Needs Element.Fire and no State.Stunned, in one call."}});
    demo.events(4.0f);
    demo.code("static const char* const kNames[] = {\"State.Stunned.Frozen\", \"State.Rooted\"};  // every tag the game uses\n"
              "registry.build(kNames, 2);                                       // match start; parents are added by themselves\n"
              "MEALKIT_FIELD(tags::TagCounts, tags, {}, \"Tags\");               // in your Pawn\n"
              "\n"
              "tags::add(p.tags, registry, frozen);                             // remove() when that source ends\n"
              "if (tags::has(p.tags, stunned)) return;                          // true for everything under State.Stunned");
}
