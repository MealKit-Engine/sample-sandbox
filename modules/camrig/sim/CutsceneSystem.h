// Vendored copy of module-camrig 0.4.0; change it in that repo (tools\module.ps1 update), not here.
#pragma once

#include "mealkit/core/Reflect.h"

#include <string_view>

// The registered system "camrig.cutscene" (docs/index.md "Cutscenes from rules"): a flow row plays a cutscene, without code.
// Which one and how often are simulation state, so every peer starts it on the same tick; view/CutsceneCue.h plays it.
namespace camrig {

MEALKIT_STRUCT(CutsceneState) {
    MEALKIT_FIELD(mealkit::u32, serial, 0, "Times a cutscene was started");
    MEALKIT_FIELD(mealkit::u32, name, 0, "Which one (hash of its name)");
};

// FNV-1a: the same on every peer
constexpr mealkit::u32 cutsceneHash(std::string_view name) {
    mealkit::u32 h = 2166136261u;
    for (const char c : name) h = (h ^ static_cast<unsigned char>(c)) * 16777619u;
    return h;
}

} // namespace camrig
