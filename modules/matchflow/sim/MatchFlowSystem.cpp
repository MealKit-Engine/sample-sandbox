// Vendored copy of module-matchflow 0.3.2; change it in that repo (tools\module.ps1 update), not here.
// Registers matchflow for module composition (docs/index.md "Designer surface"): a match system, one per match
#include "matchflow/sim/MatchFlowSystem.h"

#include "mealkit/core/SystemRegistry.h"

namespace matchflow {

namespace {

using mealkit::f32;
using mealkit::systems::Components;
using mealkit::systems::Context;

enum Event : u32 { kCountdownStart, kRoundStart, kRoundEnd, kMatchEnd };
enum Action : u32 { kFinishRound };

MatchRules rulesOf(const Tuning& t) {
    MatchRules r;
    r.minPlayers = t.minPlayers;
    r.countdown = t.countdown.value;
    r.roundLength = t.roundLength.value;
    r.roundEndDelay = t.roundEndDelay.value;
    r.rounds = t.rounds;
    r.scoreLimit = t.scoreLimit;
    r.elimination = t.elimination;
    r.teamCount = t.teamCount;
    r.coop = t.coop;
    return r;
}

// won: the round that ended had a winner. A flow row picks it with `from won` or `from lost`
void report(Context& c, u32 slot, FlowEvent e, bool won) {
    switch (e) {
    case FlowEvent::None: break;
    case FlowEvent::CountdownStart: c.emit(kCountdownStart, slot); break;
    case FlowEvent::RoundStart: c.emit(kRoundStart, slot); break;
    case FlowEvent::RoundEnd: c.emit(kRoundEnd, slot, mealkit::systems::kNoObject, 1.0f, won ? "won" : "lost"); break;
    case FlowEvent::MatchEnd: c.emit(kMatchEnd, slot); break;
    }
}

void step(Context& c, Components<Match> all) {
    const MatchRules rules = rulesOf(c.tuningAs<Tuning>());
    all.forEach([&](Match& m, u32 slot) {
        MatchPlayer players[session::kMaxPlayers];
        for (u32 i = 0; i < session::kMaxPlayers; ++i) {
            players[i].present = (m.present >> i & 1) != 0;
            players[i].alive = (m.alive >> i & 1) != 0;
            players[i].score = m.score[i];
        }
        const FlowEvent e = advanceMatch(m.flow, rules, c.tick, players);
        report(c, slot, e, m.flow.roundWinner != kNoSide);
    });
}

// finishRound: the amount is the winning side (a negative amount: nobody)
bool act(Context& c, Match& m, u32 slot, u32 action, f32 amount) {
    if (action != kFinishRound) return false;
    const FlowEvent e = finishRound(m.flow, rulesOf(c.tuningAs<Tuning>()), c.tick, amount < 0 ? kNoSide : static_cast<u32>(amount));
    report(c, slot, e, m.flow.roundWinner != kNoSide);
    return e != FlowEvent::None;
}

} // namespace

MEALKIT_SYSTEM(matchflow, "matchflow") {
    system.match = true;
    system.component<Match>();
    system.tuningType<Tuning>();
    system.events = {"countdownStart", "roundStart", "roundEnd", "matchEnd"};
    system.actions = {"finishRound"};
    system.onStep<Match, &step>();
    system.onAct<Match, &act>();
}

} // namespace matchflow
