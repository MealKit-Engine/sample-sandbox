// Vendored copy of module-camrig 0.4.0; change it in that repo (tools\module.ps1 update), not here.
#pragma once

#include "camrig/sim/CutsceneSystem.h"

#include "mealkit/camera/Brain.h"
#include "mealkit/core/Composition.h"

namespace camrig {

// Plays on a camera what flow rows ask of "camrig.cutscene". One per camera; call after each confirmed tick, and after the
// game's own camera staging, so a row wins over it. Does nothing in a game that doesn't use the system
struct CutsceneCue {
    mealkit::u32 seen = 0;

    void update(const mealkit::systems::ComponentStore& parts, mealkit::camera::Brain& brain, const mealkit::asset::Cutscenes& cutscenes) {
        const CutsceneState* state = parts.find<CutsceneState>("Match", 0, "camrig.cutscene");
        const mealkit::u32 serial = state ? state->serial : 0;
        if (serial == seen) return;
        seen = serial;
        if (serial == 0) return; // a new match
        for (mealkit::u32 i = 0; i < cutscenes.count(); ++i)
            if (cutsceneHash(cutscenes.at(i).name) == state->name) {
                brain.playCutscene(cutscenes, cutscenes.at(i).name);
                return;
            }
    }
};

} // namespace camrig
