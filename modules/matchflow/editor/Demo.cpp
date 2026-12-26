// Vendored copy of module-matchflow 0.3.0; change it in that repo (tools\module.ps1 update), not here.
// A whole match in a minute: countdown, rounds, results, with every rule to change.
#include "matchflow/sim/MatchFlow.h"

#include "mealkit/editor/ModuleDemo.h"

namespace {

using mealkit::f32;
using mealkit::u32;

constexpr u32 kPlayers = 4;
constexpr const char* kPhases[] = {"Waiting", "Countdown", "Playing", "Round end", "Results"};

struct Settings { // seconds; the game keeps these in its tuning
    int minPlayers = 2, rounds = 3, scoreLimit = 5;
    f32 countdown = 2.0f, roundLength = 15.0f, roundEnd = 2.0f;
    bool elimination = true, teams = false;
};
matchflow::MatchRules rulesOf(const Settings& s) {
    matchflow::MatchRules r;
    r.minPlayers = static_cast<u32>(s.minPlayers), r.rounds = static_cast<u32>(s.rounds), r.scoreLimit = static_cast<u32>(s.scoreLimit);
    r.countdown = mealkit::Ticks::seconds(s.countdown), r.roundLength = mealkit::Ticks::seconds(s.roundLength), r.roundEndDelay = mealkit::Ticks::seconds(s.roundEnd);
    r.elimination = s.elimination, r.teamCount = s.teams ? 2 : 0;
    return r;
}

} // namespace

MEALKIT_MODULE_DEMO(matchflow_demo, "matchflow", "Run a match from countdown to results") {
    static mealkit::editor::ModuleDemo demo = mealkit::editor::ModuleDemo::atGameRate();
    static Settings settings;
    static matchflow::MatchFlow flow;
    static matchflow::MatchPlayer players[kPlayers];
    static bool bots = true;
    static u32 dice = 1;

    const u32 steps = demo.begin(window, "Decides when a match waits, counts down, plays, ends a round and is over. The game tells it who is there, who is alive and their scores; it "
                                         "answers with what just happened.");
    const matchflow::MatchRules rules = rulesOf(settings);
    const auto side = [&](u32 s) { return s == matchflow::kNoSide ? std::string("nobody") : (settings.teams ? "team " : "player ") + std::to_string(s + 1); };
    const auto handle = [&](matchflow::FlowEvent e) {
        switch (e) {
        case matchflow::FlowEvent::None: break;
        case matchflow::FlowEvent::CountdownStart: demo.event("CountdownStart: round %u is coming", flow.round + 1); break;
        case matchflow::FlowEvent::RoundStart:
            for (matchflow::MatchPlayer& p : players) p.alive = true, p.score = 0; // the game's own reset
            demo.event("RoundStart: round %u", flow.round);
            break;
        case matchflow::FlowEvent::RoundEnd: demo.event("RoundEnd: %s won", side(flow.roundWinner).c_str()); break;
        case matchflow::FlowEvent::MatchEnd: demo.event("MatchEnd: %s won the match", side(flow.matchWinner).c_str()); break;
        }
    };
    if (demo.restarted()) {
        for (matchflow::MatchPlayer& p : players) p = {true, true, 0};
        dice = 1;
        handle(matchflow::startMatchFlow(flow, rules, 0, players));
    }
    for (u32 i = 0; i < steps; ++i) {
        const u32 tick = demo.nextTick();
        if (bots && flow.phase == matchflow::FlowPhase::Playing && tick % 20 == 0) {
            dice = dice * 1103515245u + 12345u;
            matchflow::MatchPlayer& p = players[(dice >> 16) % kPlayers];
            if (p.present && p.alive) ++p.score;
        }
        handle(matchflow::advanceMatch(flow, rules, tick, players));
    }

    demo.beginMain();
    demo.section("The match");
    const f32 gap = ImGui::GetStyle().ItemSpacing.x, box = (ImGui::GetContentRegionAvail().x - gap * 4.0f) / 5.0f;
    const auto c = demo.canvas("##phases", 0.0f, ImGui::GetFontSize() * 3.4f);
    for (int p = 0; p < 5; ++p) {
        const f32 x = static_cast<f32>(p) * (box + gap);
        const bool now = static_cast<int>(flow.phase) == p;
        c.draw->AddRectFilled(c(x, 0), c(x + box, c.size.y), now ? ImGui::GetColorU32(mkkit::accent()) : ImGui::GetColorU32(ImGuiCol_FrameBgHovered, 0.5f), 5.0f);
        const ImVec2 size = ImGui::CalcTextSize(kPhases[p]);
        c.draw->AddText(c(x + (box - size.x) * 0.5f, ImGui::GetFontSize() * 0.6f), ImGui::GetColorU32(now ? ImGuiCol_Text : ImGuiCol_TextDisabled), kPhases[p]);
        const bool timed = now && p >= 1 && p <= 3 && !(p == 2 && !rules.roundLength);
        if (!timed) continue;
        char left[24];
        std::snprintf(left, sizeof(left), "%.1f s", static_cast<double>(mealkit::Ticks{flow.phaseEnd.remaining(demo.tick())}.toSeconds()));
        const ImVec2 ls = ImGui::CalcTextSize(left);
        c.draw->AddText(c(x + (box - ls.x) * 0.5f, ImGui::GetFontSize() * 1.8f), ImGui::GetColorU32(ImGuiCol_Text), left);
    }
    demo.endCanvas(c);
    ImGui::TextDisabled("Round %u of %d", flow.round, settings.rounds);
    if (ImGui::BeginTable("##players", 5, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
        ImGui::TableSetupColumn("Player");
        ImGui::TableSetupColumn("Here");
        ImGui::TableSetupColumn("Alive");
        ImGui::TableSetupColumn("Score");
        ImGui::TableSetupColumn("Rounds won");
        ImGui::TableHeadersRow();
        for (u32 i = 0; i < kPlayers; ++i) {
            matchflow::MatchPlayer& p = players[i];
            ImGui::PushID(static_cast<int>(i));
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::AlignTextToFramePadding();
            if (settings.teams) ImGui::Text("Player %u (team %u)", i + 1, matchflow::matchSide(rules, i) + 1);
            else ImGui::Text("Player %u", i + 1);
            ImGui::TableNextColumn();
            mkkit::checkbox("##here", &p.present);
            ImGui::TableNextColumn();
            mkkit::checkbox("##alive", &p.alive);
            ImGui::TableNextColumn();
            if (demo.button("+1")) ++p.score;
            ImGui::SameLine();
            ImGui::Text("%u", p.score);
            ImGui::TableNextColumn();
            ImGui::Text("%u", flow.roundWins[matchflow::matchSide(rules, i)]);
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    demo.endMain();

    demo.beginSide();
    demo.section("Rules");
    ImGui::PushItemWidth(-FLT_MIN);
    ImGui::SliderInt("##min", &settings.minPlayers, 1, 4, "starts with %d players");
    ImGui::SliderFloat("##countdown", &settings.countdown, 0.0f, 5.0f, "countdown %.1f s");
    ImGui::SliderFloat("##length", &settings.roundLength, 0.0f, 60.0f, settings.roundLength > 0.0f ? "a round lasts %.0f s" : "no time limit");
    ImGui::SliderInt("##score", &settings.scoreLimit, 0, 20, settings.scoreLimit ? "%d points win a round" : "no score limit");
    ImGui::SliderInt("##rounds", &settings.rounds, 1, 7, "best of %d");
    ImGui::PopItemWidth();
    mkkit::checkbox("Last one alive wins the round", &settings.elimination);
    mkkit::checkbox("Two teams", &settings.teams);
    mkkit::checkbox("Players score by themselves", &bots);
    if (demo.button("End the round, player 1 wins")) handle(matchflow::finishRound(flow, rules, demo.tick(), 0));
    demo.endSide();

    demo.lookFor({{"Untick Alive for three players", "The round ends: one side is left."},
                  {"Let it run", "The match ends as soon as someone has more than half of the rounds."},
                  {"Untick Here for everyone but one, then start over", "It waits until enough players are there."}});
    demo.events();
    demo.code("MEALKIT_FIELD(matchflow::MatchFlow, flow, {}, \"Match\");           // in your WorldState\n"
              "\n"
              "switch (matchflow::advanceMatch(world.state.flow, world.rules, tick, players)) {   // once a tick\n"
              "case matchflow::FlowEvent::RoundStart: resetRound(world); break;\n"
              "case matchflow::FlowEvent::RoundEnd: /* flow.roundWinner */ break;\n"
              "case matchflow::FlowEvent::MatchEnd: /* flow.matchWinner */ break;\n"
              "default: break;\n"
              "}");
}
