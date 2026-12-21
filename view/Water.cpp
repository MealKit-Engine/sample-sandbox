#include "view/Water.h"

#include <algorithm>
#include <cmath>

using namespace mealkit;

namespace sandbox {
namespace {

constexpr f64 kRingSeconds = 2.2; // how long the renderer shows a ripple
constexpr f64 kWakeSeconds = 0.3; // between the ripples behind something moving at the surface
constexpr f32 kWakeSpeed = 0.6f;  // m/s across the surface
constexpr f32 kSplashSpeed = 2.0f; // m/s downward: slower than this only ripples

} // namespace

void WaterView::load(const scene::Scene& scene) {
    volumes = sim::readWaterVolumes(scene);
    splashes.clear();
    under = false;
    m_pawns.clear();
    m_props.clear();
    m_rings.clear();
}

void WaterView::ring(Vec3 position, f32 strength, f64 viewTime) {
    const sim::WaterVolume* v = sim::waterAt(volumes, position);
    if (!v) return;
    if (m_rings.size() >= render::kMaxRipplesPerFrame) m_rings.erase(m_rings.begin());
    m_rings.push_back({{position.x, v->max.y, position.z}, v->water.flow, viewTime, strength});
}

// bottom: the lowest point of the body, height: from there to its top
void WaterView::track(Body& body, u32 generation, Vec3 bottom, f32 height, Vec3 velocity, f64 viewTime) {
    const f32 depth = sim::waterDepth(volumes, bottom);
    if (body.generation != generation) { // first seen (or respawned): no splash for where it starts
        body = {generation, depth > 0.0f, viewTime};
        return;
    }
    const bool wet = body.wet ? depth > 0.0f : depth > 0.05f; // resting right at the surface doesn't flicker
    if (wet != body.wet) {
        const f32 strength = std::clamp(std::abs(velocity.y) / 6.0f, 0.35f, 1.0f);
        if (wet && velocity.y < -kSplashSpeed)
            if (const sim::WaterVolume* v = sim::waterAt(volumes, bottom))
                splashes.push_back({"Splash", {bottom.x, v->max.y, bottom.z}});
        ring(bottom, strength, viewTime);
        body.wet = wet;
        body.wake = viewTime;
    } else if (wet && depth < height && velocity.x * velocity.x + velocity.z * velocity.z > kWakeSpeed * kWakeSpeed &&
               viewTime - body.wake >= kWakeSeconds) {
        ring(bottom, 0.35f, viewTime);
        body.wake = viewTime;
    }
}

void WaterView::onTick(const World& world, f64 viewTime) {
    if (volumes.empty()) return;
    const WorldState& state = world.state;
    const f32 half = world.tuning.pawnHalfHeight;
    m_pawns.resize(state.pawns.capacity());
    m_props.resize(state.props.capacity());
    for (auto [id, pawn] : state.pawns)
        track(m_pawns[id.slot], id.generation, pawn.position - Vec3{0.0f, half, 0.0f}, half * 2.0f, pawn.velocity, viewTime);
    for (auto [id, prop] : state.props)
        track(m_props[id.slot], id.generation, prop.position - Vec3{0.0f, prop.halfExtents.y, 0.0f}, prop.halfExtents.y * 2.0f,
              world.physics.linearVelocity(prop.body), viewTime);
}

bool WaterView::footstep(Vec3 position, f64 viewTime) {
    if (sim::waterDepth(volumes, position) <= 0.05f) return false;
    ring(position, 0.35f, viewTime);
    return true;
}

void WaterView::apply(f64 viewTime, const WaterLook& look, render::FrameParams& frame, render::DrawList& out) {
    std::erase_if(m_rings, [&](const Ring& r) { return viewTime - r.start >= kRingSeconds; });
    m_drawn.clear();
    for (const Ring& r : m_rings) {
        const f32 age = static_cast<f32>(viewTime - r.start);
        m_drawn.push_back({r.position + r.flow * age, age, r.strength});
    }
    frame.ripples = m_drawn.data();
    frame.rippleCount = static_cast<u32>(m_drawn.size());

    // What the renderer draws around each body of water. The reflection is of one height: the surface nearest the camera, seen from above
    m_areas.clear();
    f32 nearest = 0.0f;
    for (const sim::WaterVolume& v : volumes) {
        m_areas.push_back({v.min, v.max, v.water.flow, look.caustics, look.wetBand});
        if (!look.reflection || frame.cameraPos.y <= v.max.y) continue;
        const Vec3 to = {std::clamp(frame.cameraPos.x, v.min.x, v.max.x) - frame.cameraPos.x, v.max.y - frame.cameraPos.y,
                         std::clamp(frame.cameraPos.z, v.min.z, v.max.z) - frame.cameraPos.z};
        if (!frame.planarReflection || lengthSq(to) < nearest) {
            nearest = lengthSq(to);
            frame.planarReflection = true;
            frame.reflectionHeight = v.max.y;
        }
    }
    frame.waterAreas = m_areas.data();
    frame.waterAreaCount = static_cast<u32>(m_areas.size());

    under = sim::waterDepth(volumes, frame.cameraPos) > 0.0f;
    if (!under) return;
    frame.fogColor = look.underColor;
    frame.fogDensity = look.underFog;
    frame.heightFogDensity = 0.0f;
    frame.post.vignette = std::max(frame.post.vignette, look.underVignette);
    if (look.underWobble > 0.0f) // a distortion around the view, wide enough to cover the screen
        out.addDistortion({frame.cameraPos + frame.cameraForward, 3.0f, look.underWobble, 0.0f, 1.0f});
}

} // namespace sandbox
