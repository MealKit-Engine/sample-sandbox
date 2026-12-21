#pragma once

#include "sim/World.h"
#include "view/ViewTuning.h"

#include "mealkit/render/DrawList.h"
#include "mealkit/render/Renderer.h"
#include "mealkit/scene/Scene.h"
#include "mealkit/sim/Water.h"

#include <string>
#include <vector>

// Water in the view: splashes and ripples where characters and boxes meet a surface, what the renderer needs to draw the water (areas,
// reflection) and the look from under it. The simulation is only read.
namespace sandbox {

struct WaterView {
    std::vector<mealkit::sim::WaterVolume> volumes;

    struct Splash {
        std::string row; // feedback table row
        Vec3 position;
    };
    std::vector<Splash> splashes; // found by onTick, played and cleared by GameSession through ctx.feedback
    bool under = false;           // the camera was below a surface in the last apply (GameSession muffles the sound)

    void load(const mealkit::scene::Scene& scene); // at match start (flattened scene)
    void onTick(const World& world, mealkit::f64 viewTime);
    // A footstep under water makes a ripple instead of dust: true when it was one
    bool footstep(Vec3 position, mealkit::f64 viewTime);
    // Areas, ripples and the reflection height for the surface, and water fog, tint and wobble when the camera is below it (after the camera
    // and applyEnvironment)
    void apply(mealkit::f64 viewTime, const WaterLook& look, mealkit::render::FrameParams& frame, mealkit::render::DrawList& out);

private:
    struct Body { // per Pawn and Prop slot
        u32 generation = 0;
        bool wet = false;
        mealkit::f64 wake = 0.0; // view time of the last wake ripple
    };
    struct Ring {
        Vec3 position; // on the surface
        Vec3 flow;     // carries the ring along
        mealkit::f64 start = 0.0;
        f32 strength = 1.0f;
    };
    void track(Body& body, u32 generation, Vec3 bottom, f32 height, Vec3 velocity, mealkit::f64 viewTime);
    void ring(Vec3 position, f32 strength, mealkit::f64 viewTime);
    std::vector<Body> m_pawns, m_props;
    std::vector<Ring> m_rings;                    // oldest first
    std::vector<mealkit::render::Ripple> m_drawn; // the frame points at these
    std::vector<mealkit::render::WaterArea> m_areas; // likewise
};

} // namespace sandbox
