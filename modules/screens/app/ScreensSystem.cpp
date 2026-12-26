// Vendored copy of module-screens 0.3.0; change it in that repo (tools\module.ps1 update), not here.
// Registers screens for module composition (docs/index.md "Designer surface"): a view system, so composition turns the
// screen flow on and gives its numbers; nothing of it is simulation state
#include "screens/app/Flow.h"

#include "mealkit/core/SystemRegistry.h"

namespace screens {

MEALKIT_STRUCT(Tuning) {
    MEALKIT_FIELD(mealkit::f32, resultsSeconds, 20.0f, "Results stay this long, then the host returns everyone to the lobby (s)");
    MEALKIT_FIELD(mealkit::f32, chatShowSeconds, 8.0f, "New chat lines stay on the HUD this long during a match (s)");
};

// Fills the numbers of what the game tells the flow every frame
inline void applyTuning(FlowGame& game, const Tuning& t) {
    game.resultsSeconds = t.resultsSeconds;
    game.chatShowSeconds = t.chatShowSeconds;
}

MEALKIT_SYSTEM(screens, "screens") {
    system.view = true;
    system.tuningType<Tuning>();
}

} // namespace screens
