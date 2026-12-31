// Vendored copy of module-camrig 0.4.0; change it in that repo (tools\module.ps1 update), not here.
#include "camrig/sim/CutsceneSystem.h"

#include "mealkit/core/SystemRegistry.h"

#include <string>
#include <vector>

namespace camrig {
namespace {

using mealkit::systems::Context;
using mealkit::systems::FileNames;
using mealkit::systems::SourceFile;

struct Names {};

// The cutscene files give the names a row may say (`with`): a misspelled one is reported when the match is set up
bool load(Names&, const std::vector<SourceFile>& files, FileNames& names, std::vector<std::string>&) {
    for (const SourceFile& file : files) {
        const size_t slash = file.asset.find_last_of('/'), dot = file.asset.find_last_of('.');
        const size_t from = slash == std::string::npos ? 0 : slash + 1;
        names.with.push_back(file.asset.substr(from, dot - from));
    }
    return true;
}

bool act(Context& c, CutsceneState& state, mealkit::u32, mealkit::u32, mealkit::f32) {
    if (!c.name) return false;
    ++state.serial;
    state.name = cutsceneHash(c.name);
    return true;
}

} // namespace

MEALKIT_SYSTEM(camrigCutscene, "camrig.cutscene") {
    system.match = true;
    system.component<CutsceneState>();
    system.files<Names, &load>("cutscenes", ".cutscene");
    system.actions = {"play"};
    system.named = {"play"};
    system.onAct<CutsceneState, &act>();
}

} // namespace camrig
