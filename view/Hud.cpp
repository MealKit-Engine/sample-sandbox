#include "view/Hud.h"

#include "cooldown/view/CooldownView.h"
#include "vehicle/view/VehicleView.h"

#include <algorithm>

using namespace mealkit;

namespace sandbox {

void fillHud(const World& world, u32 roundLength, u8 localPlayer, const ViewTuning& look,
             const std::array<std::string, session::kMaxPlayers>& names, HudVm& vm) {
    const WorldState& state = world.state;
    const f32 rate = static_cast<f32>(reflect::tickRate());
    const matchflow::MatchFlow flow = matchFlow(state);
    const u32 left = flow.phaseEnd.remaining(state.tick);
    vm.countdown = flow.phase == MatchPhase::Countdown ? (left + static_cast<u32>(rate) - 1) / static_cast<u32>(rate) : 0;
    if (roundLength == 0) {
        vm.time = static_cast<f32>(state.tick) / rate; // endless match: elapsed time
        vm.go = false;
    } else {
        vm.time = flow.phase == MatchPhase::Countdown ? static_cast<f32>(roundLength) / rate
                  : flow.phase == MatchPhase::Playing ? static_cast<f32>(left) / rate
                                                       : 0.0f;
        vm.go = flow.phase == MatchPhase::Playing && roundLength - left < static_cast<u32>(rate);
    }
    vm.playersCount = std::min<u32>(state.playerCount, session::kMaxPlayers);
    for (u32 i = 0; i < vm.playersCount; ++i) {
        PlayerRowVm& row = vm.players[i];
        row.name = names[i];
        row.falls = state.slots[i].falls;
        row.you = i == localPlayer;
        row.color = look.playerColors[i];
    }
    const Pawn* pawn = playerPawn(state, localPlayer);
    vm.alive = pawn != nullptr;
    const Car* car = playerCar(state, localPlayer);
    vm.driving = car != nullptr;
    vm.carSpeed = car ? static_cast<u32>(vehicle::kmPerHour(car->drive) + 0.5f) : 0;
    vm.carNear = flow.phase == MatchPhase::Playing && carInReach(world, localPlayer);
    const cooldown::Cooldown* push = playerPushCooldown(state, localPlayer);
    vm.pushReady = push ? cooldown::readiness(*push, state.tick) : 1.0f;
}

} // namespace sandbox
