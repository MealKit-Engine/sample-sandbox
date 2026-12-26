// Vendored copy of module-screens 0.3.0; change it in that repo (tools\module.ps1 update), not here.
// The way through the screens around a match, one button at a time.
#include "mealkit/editor/ModuleDemo.h"

namespace {

using mealkit::f32;

enum Screen { kTitle, kMenu, kJoin, kLobby, kLoading, kMatch, kPause, kResults, kMessage, kScreens };
struct Place {
    const char* name;
    f32 x, y; // column and row
};
constexpr Place kPlaces[kScreens] = {{"title", 0, 1}, {"menu", 1, 1}, {"join", 1, 2}, {"lobby", 2, 1}, {"loading", 3, 1}, {"match", 4, 1}, {"pause", 4, 0}, {"results", 4, 2}, {"message", 2, 0}};
struct Way {
    Screen from, to;
    const char* button; // what is pressed, or what happens
    const char* does;   // what the module calls or waits for
};
constexpr Way kWays[] = {
    {kTitle, kMenu, "Press any key", "opens the menu"},
    {kMenu, kLobby, "Play solo", "ctx.match.playOffline()"},
    {kMenu, kLobby, "Host a room", "ctx.match.host()"},
    {kMenu, kJoin, "Join a room", "looks for rooms on this network"},
    {kJoin, kLobby, "Pick a room", "ctx.match.join(address)"},
    {kJoin, kMessage, "The room is full", "the reason, in the player's language"},
    {kJoin, kMenu, "Back", "nothing was opened"},
    {kLobby, kLoading, "Start", "ctx.match.start(), when everyone is ready"},
    {kLobby, kMenu, "Leave", "ctx.match.leave()"},
    {kLoading, kMatch, "Everyone has loaded", "FlowGame::inMatch"},
    {kMatch, kPause, "Escape", "solo: pausesSimulation() is true"},
    {kPause, kMatch, "Continue", "input goes back to the game"},
    {kPause, kMenu, "Leave", "ctx.match.leave()"},
    {kMatch, kResults, "The match is decided", "FlowGame::results, from the game's state"},
    {kMatch, kMessage, "The host is gone", "the session ended"},
    {kResults, kLobby, "Back to the lobby", "ctx.match.returnToLobby(), or after resultsSeconds"},
    {kMessage, kMenu, "OK", "back to the menu"},
};

} // namespace

MEALKIT_MODULE_DEMO(screens_demo, "screens", "Walk through the screens around a match") {
    static mealkit::editor::ModuleDemo demo;
    static Screen now = kTitle;

    demo.begin(window, "Title, menu, rooms, lobby, loading, pause and results, working from the start. The game says when it is in a match and when it is decided; the module opens "
                       "and closes the screens.");
    if (demo.restarted()) now = kTitle;

    demo.beginMain();
    const f32 em = ImGui::GetFontSize();
    const auto c = demo.canvas("##map", 0.0f, em * 17.0f);
    const f32 wide = c.size.x / 5.0f, high = c.size.y / 3.0f, bw = wide * 0.36f, bh = em * 1.1f;
    const auto center = [&](Screen s) { return c((kPlaces[s].x + 0.5f) * wide, (kPlaces[s].y + 0.5f) * high); };
    for (const Way& w : kWays) {
        const ImVec2 a = center(w.from), b = center(w.to);
        const f32 dx = b.x - a.x, dy = b.y - a.y;
        const f32 edge = std::min(dx != 0.0f ? bw / std::abs(dx) : 1e9f, dy != 0.0f ? bh / std::abs(dy) : 1e9f); // where the line leaves a box
        const ImVec2 from(a.x + dx * edge, a.y + dy * edge), to(b.x - dx * edge, b.y - dy * edge);
        const ImU32 color = w.from == now ? ImGui::GetColorU32(mkkit::accentHover()) : ImGui::GetColorU32(ImGuiCol_TextDisabled, 0.4f);
        c.draw->AddLine(from, to, color, w.from == now ? 2.0f : 1.0f);
        const f32 length = std::max(std::sqrt(dx * dx + dy * dy), 1.0f), ux = dx / length, uy = dy / length;
        c.draw->AddTriangleFilled(to, ImVec2(to.x - ux * 8 - uy * 4, to.y - uy * 8 + ux * 4), ImVec2(to.x - ux * 8 + uy * 4, to.y - uy * 8 - ux * 4), color);
    }
    for (int s = 0; s < kScreens; ++s) {
        const ImVec2 p = center(static_cast<Screen>(s)), size = ImGui::CalcTextSize(kPlaces[s].name);
        const ImVec2 a(p.x - bw, p.y - bh), b(p.x + bw, p.y + bh);
        c.draw->AddRectFilled(a, b, s == now ? ImGui::GetColorU32(mkkit::accent()) : demo.solid(), 5.0f);
        c.draw->AddText(ImVec2(p.x - size.x * 0.5f, p.y - size.y * 0.5f), ImGui::GetColorU32(ImGuiCol_Text), kPlaces[s].name);
    }
    demo.endCanvas(c);
    demo.endMain();

    demo.beginSide();
    demo.section(kPlaces[now].name);
    const Screen here = now;
    for (const Way& w : kWays) {
        if (w.from != here) continue;
        ImGui::PushID(&w);
        if (demo.button(w.button, -FLT_MIN)) {
            now = w.to;
            demo.event("%s -> %s: %s", kPlaces[w.from].name, kPlaces[w.to].name, w.does);
        }
        ImGui::PopID();
        ImGui::TextDisabled("%s", w.does);
    }
    demo.endSide();

    demo.lookFor({{"Play solo and win", "What the game has to report is two values: inMatch and results."},
                  {"Lose the host in a match", "A notice says why, then the menu: the game writes nothing for it."},
                  {"See the real screens", "Press Play in the editor with menus on. The module's Screens window lists the files and makes your own copies."}});
    demo.events();
    demo.code("screens::Flow m_flow;                                            // in your GameSession\n"
              "\n"
              "screens::FlowGame flow;                                          // update(), every frame\n"
              "flow.playerColors = look.playerColors;\n"
              "flow.inMatch = started();\n"
              "flow.results = started() && sim().world().state.flow.phase == matchflow::FlowPhase::Results;\n"
              "m_flow.update(ctx, flow, screens::saveFields(m_save), screens::hudChat(m_hudVm, m_hud), dt);\n"
              "if (m_flow.blocksInput()) { /* no input to the game */ }");
}
