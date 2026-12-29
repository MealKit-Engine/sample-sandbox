#pragma once

#include "ai/sim/Utility.h" // source module modules/ai
#include "mealkit/core/Math.h"
#include "mealkit/core/Reflect.h"
#include "mealkit/sim/Fracture.h"
#include "mealkit/sim/Movement.h"
#include "mealkit/sim/NavGrid.h"
#include "vehicle/sim/Vehicle.h" // source module modules/vehicle

// Game tuning values: assets/game.tuning (edited in the editor [Tuning] panel). The World copies it at match start and reads it as world.tuning.
// In multiplayer it's fixed at match start and goes into the content hash (peers using different values are rejected).
// In editor solo play, changing values applies immediately (World::setTuning).
// Values that differ per map (areas, counts, heights) go in scene objects (sim/Objects.h), values with many rows of the same shape (box kinds) in tables (sim/Tables.h),
// and display-only values in view/ViewTuning.h (docs/CODING_MODEL.md "Where to put numbers").
namespace sandbox {

// A small open buggy, but as heavy as a truck: it has to plough through this arena's 2000 boxes (about 150 kg each)
inline vehicle::Tuning defaultBuggy() {
    vehicle::Tuning t;
    t.halfSize = {0.75f, 0.3f, 1.5f};
    t.mass = 3000.0f;
    t.topSpeed = 22.0f;
    t.acceleration = 20.0f;
    t.grip = 2.2f;
    t.braking = 22.0f;
    t.drive = vehicle::Drivetrain::All;
    t.fastSteering = 0.2f;
    t.wheelRadius = 0.4f;
    t.axleFront = 1.05f;
    t.axleRear = 1.05f;
    t.wheelSide = 0.8f;
    t.springFrequency = 2.2f;
    t.rollResistance = 0.9f;
    t.recoverAfter = mealkit::Ticks::seconds(1.0f);
    return t;
}

MEALKIT_STRUCT(Tuning) {
    // Match (countdown, rounds, score limit and teams are matchflow's settings in assets/game.compose)
    MEALKIT_FIELD(mealkit::u32, lives, 0, "목숨 (0이면 무한. 다 잃은 쪽을 탈락시키려면 game.compose에서 matchflow의 elimination도 켠다)|group=경기");
    // Movement (engine movement modes, mealkit/sim/Movement.h: the mode is per body kind in tables/bodies.table)
    MEALKIT_FIELD(mealkit::sim::MoveTuning, move, {}, "이동|group=이동과 중력");
    MEALKIT_FIELD(mealkit::Vec3, gravity, (mealkit::Vec3{0.0f, -20.0f, 0.0f}), "중력 (m/s²)");
    // Pushing
    MEALKIT_FIELD(mealkit::f32, pushRadius, 7.0f, "밀치기 범위|range=0..30|unit=m");
    MEALKIT_FIELD(mealkit::f32, pushSpeed, 18.0f, "밀치기 수평 속도|range=0..60|unit=m/s");
    MEALKIT_FIELD(mealkit::f32, pushLift, 7.0f, "밀치기 위로 속도|range=0..30|unit=m/s");
    MEALKIT_FIELD(mealkit::Ticks, knockdown, mealkit::Ticks::seconds(1.2f), "래그돌이 밀려 넘어져 있는 시간 (초)");
    MEALKIT_FIELD(mealkit::f32, pushSpin, 8.0f, "밀치기 회전|range=0..30|unit=rad/s");
    // Combat (max health and effect 1, the daze a push applies, are settings in assets/game.compose)
    MEALKIT_FIELD(mealkit::u32, pushDamage, 10, "밀치기 피해 (체력이 0이 되면 떨어진 것처럼 리스폰)|group=전투");
    // Respawn/AI
    MEALKIT_FIELD(mealkit::Ticks, respawn, mealkit::Ticks::seconds(1.5f), "리스폰 대기 (초)|group=리스폰과 AI");
    MEALKIT_FIELD(mealkit::u32, aiPawns, 2, "AI 캐릭터 수");
    MEALKIT_FIELD(mealkit::Ticks, aiThink, mealkit::Ticks::seconds(1.3333f), "AI 판단 간격 (초)");
    MEALKIT_FIELD(mealkit::f32, aiSpeedScale, 0.7f, "AI 이동 속도 비율|range=0..2");
    MEALKIT_FIELD(mealkit::f32, aiPatrolReach, 0.8f, "AI 순찰 점에 닿았다고 보는 거리|unit=m");
    MEALKIT_FIELD(mealkit::u32, aiPatrolStep, 3000, "AI 순찰 점이 한 번에 나아가는 길이|unit=mm");
    MEALKIT_FIELD(mealkit::f32, aiTargetMin, 4.0f, "AI 목표 지점 최소 거리|unit=m");
    MEALKIT_FIELD(mealkit::f32, aiTargetMax, 14.0f, "AI 목표 지점 최대 거리|unit=m");
    MEALKIT_FIELD(mealkit::u32, aiJumpOneIn, 4, "AI가 목표를 바꿀 때 점프할 확률 (1/N)");
    MEALKIT_FIELD(mealkit::u32, aiPushOneIn, 3, "AI가 목표를 바꿀 때 밀칠 확률 (1/N)");
    MEALKIT_FIELD(mealkit::sim::NavBakeSettings, nav, {}, "AI 길찾기 그리드");
    MEALKIT_FIELD(ai::Tuning, ai, {}, "AI 모듈 (판단 간격, 유지 시간, 기억 시간)");
    MEALKIT_FIELD(mealkit::f32, aiSightRange, 18.0f, "AI 시야 거리|unit=m");
    MEALKIT_FIELD(mealkit::f32, aiSightAngle, 140.0f, "AI 시야각 (도, 정면 기준 양쪽 합)|range=10..360|unit=°");
    MEALKIT_FIELD(mealkit::f32, aiChaseRange, 20.0f, "이 거리 안이면 추격 점수가 오름|unit=m");
    MEALKIT_FIELD(mealkit::u32, aiWanderScore, 300, "배회 점수 (1000 = 1.0, 추격/도망 점수와 겨룸)|range=0..1000");
    MEALKIT_FIELD(mealkit::f32, aiFleeDistance, 10.0f, "도망칠 때 잡는 거리|unit=m");
    MEALKIT_FIELD(mealkit::f32, pushNoise, 12.0f, "밀치기 소리가 들리는 거리|unit=m");
    MEALKIT_FIELD(mealkit::u32, aiPathsPerTick, 2, "틱당 AI 길찾기 수 (컨트롤러 순서)");
    MEALKIT_FIELD(mealkit::u32, aiPathExpand, 4096, "길찾기 한 번에 살펴보는 최대 칸 수");
    MEALKIT_FIELD(bool, navDebug, false, "길찾기 그리드와 AI 경로 그리기 (디버그)");
    // Character bodies
    MEALKIT_FIELD(mealkit::f32, pawnHalfHeight, 0.9f, "캐릭터 반 높이|group=캐릭터 몸|unit=m");
    MEALKIT_FIELD(mealkit::f32, pawnRadius, 0.45f, "캐릭터 반지름|unit=m");
    MEALKIT_FIELD(mealkit::f32, pawnMass, 80.0f, "캐릭터 질량|unit=kg");
    MEALKIT_FIELD(mealkit::f32, spawnSpacing, 1.2f, "스폰 지점보다 많을 때 옆으로 비켜 서는 거리 (m)");
    // Cars (the scene's CarSpawn objects)
    MEALKIT_FIELD(vehicle::Tuning, car, defaultBuggy(), "차|group=차");
    MEALKIT_FIELD(mealkit::f32, carReach, 3.0f, "차에 탈 수 있는 거리|range=0..10|unit=m");
    MEALKIT_FIELD(mealkit::f32, carPushed, 0.4f, "밀치기가 차를 미는 비율 (상자 = 1)|range=0..2");
    MEALKIT_FIELD(mealkit::Ticks, carJump, mealkit::Ticks::seconds(0.5f), "차가 이만큼 떠 있다 내려오면 점프로 친다 (초)");
    MEALKIT_FIELD(mealkit::u32, questEffect, 4, "퀘스트를 끝낸 사람이 받는 효과 번호 (game.compose의 effects, 0이면 없음)");
    // Things that break (the scene's Breakable objects, engine mealkit/sim/Fracture.h)
    MEALKIT_FIELD(mealkit::sim::BreakTuning, breaking, {}, "부서지는 물체|group=부서지는 물체");
    // Scene
    MEALKIT_FIELD(mealkit::f32, solidFriction, 0.8f, "씬 충돌 물체 마찰|group=씬|range=0..2");
    MEALKIT_FIELD(mealkit::f32, padBelow, 0.3f, "점프대 윗면 아래로 감지 (m)");
    MEALKIT_FIELD(mealkit::f32, padAbove, 0.4f, "점프대 윗면 위로 감지 (m)");
    // View notifications (material for sound/effects. Not part of the state)
    MEALKIT_FIELD(mealkit::f32, impactSpeed, 3.0f, "충돌 이벤트를 내는 최소 속도|group=보기 알림|unit=m/s");
    MEALKIT_FIELD(mealkit::u32, impactsPerTick, 8, "틱당 충돌 이벤트 수 (센 것부터)");
};

} // namespace sandbox
