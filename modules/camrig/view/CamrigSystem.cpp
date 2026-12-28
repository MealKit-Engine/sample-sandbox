// Vendored copy of module-camrig 0.3.2; change it in that repo (tools\module.ps1 update), not here.
// Registers camrig for module composition (docs/index.md "Designer surface"): a view system, so composition turns it on and
// gives its numbers; nothing of it is simulation state
#include "camrig/view/CamrigSystem.h"

#include "mealkit/core/SystemRegistry.h"

namespace camrig {

MEALKIT_SYSTEM(camrig, "camrig") {
    system.view = true;
    system.tuningType<Tuning>();
}

} // namespace camrig
