// Vendored copy of module-camrig 0.3.0; change it in that repo (tools\module.ps1 update), not here.
// The two camera controls: turning around a character in 3D, and following one in 2D.
#include "camrig/view/Orbit.h"
#include "camrig/view/Side2D.h"

#include "mealkit/core/DetMath.h"
#include "mealkit/editor/ModuleDemo.h"

#include <cmath>

namespace {

using mealkit::f32;
using mealkit::u32;
using mealkit::Vec2;
using mealkit::Vec3;

constexpr f32 kPi = mealkit::kDetPi;

struct Box {
    Vec3 center, half;
};
constexpr Box kBoxes[] = {{{6, 1, 5}, {1, 1, 1}}, {{-7, 1.5f, 3}, {1, 1.5f, 1}}, {{3, 0.5f, -8}, {2, 0.5f, 1}}};
constexpr Box kWall{{0, 2, -4}, {5, 2, 0.2f}};

// Where a segment enters a box, 0 to 1
bool enters(const Box& b, Vec3 from, Vec3 to, f32& fraction) {
    f32 t0 = 0.0f, t1 = 1.0f;
    const f32 p[] = {from.x - b.center.x, from.y - b.center.y, from.z - b.center.z}, d[] = {to.x - from.x, to.y - from.y, to.z - from.z}, h[] = {b.half.x, b.half.y, b.half.z};
    for (int i = 0; i < 3; ++i) {
        if (std::fabs(d[i]) < 1e-6f) {
            if (std::fabs(p[i]) > h[i]) return false;
            continue;
        }
        const f32 a = (-h[i] - p[i]) / d[i], c = (h[i] - p[i]) / d[i];
        t0 = std::max(t0, std::min(a, c)), t1 = std::min(t1, std::max(a, c));
    }
    if (t0 > t1) return false;
    fraction = t0;
    return true;
}

// Lines through the camera's eye
struct Eye {
    mealkit::camera::CameraPose pose;
    const mealkit::editor::ModuleDemo::Canvas& c;
    void line(Vec3 a, Vec3 b, ImU32 color, f32 thick = 1.0f) const {
        const Vec3 x = mealkit::rotate(pose.rotation, {1, 0, 0}), y = mealkit::rotate(pose.rotation, {0, 1, 0}), z = pose.forward();
        const auto see = [&](Vec3 p) {
            const Vec3 d = p - pose.position;
            return Vec3{mealkit::dot(d, x), mealkit::dot(d, y), mealkit::dot(d, z)};
        };
        Vec3 p = see(a), q = see(b);
        constexpr f32 kNear = 0.1f;
        if (p.z < kNear && q.z < kNear) return;
        if (p.z < kNear) p = p + (q - p) * ((kNear - p.z) / (q.z - p.z));
        if (q.z < kNear) q = q + (p - q) * ((kNear - q.z) / (p.z - q.z));
        const f32 k = c.size.y * 0.5f / std::tan(pose.fovDegrees * kPi / 360.0f);
        const auto at = [&](Vec3 v) { return c(c.size.x * 0.5f + v.x / v.z * k, c.size.y * 0.5f - v.y / v.z * k); };
        c.draw->AddLine(at(p), at(q), color, thick);
    }
    void box(const Box& b, ImU32 color) const {
        const auto corner = [&](int i) {
            return b.center + Vec3{i & 1 ? b.half.x : -b.half.x, i & 2 ? b.half.y : -b.half.y, i & 4 ? b.half.z : -b.half.z};
        };
        for (int i = 0; i < 8; ++i)
            for (int bit = 1; bit < 8; bit <<= 1)
                if (!(i & bit)) line(corner(i), corner(i | bit), color, 1.5f);
    }
};

} // namespace

MEALKIT_MODULE_DEMO(camrig_demo, "camrig", "Turn a camera around a character and follow one in 2D") {
    static mealkit::editor::ModuleDemo demo(60.0f);
    static int mode = 0;
    static f32 time = 0.0f;
    static bool walking = true, wall = false;
    static camrig::OrbitControl orbit;
    static camrig::OrbitSettings orbitSettings;
    static mealkit::camera::Brain brain;
    static mealkit::scene::VirtualCameraFields arm;
    static camrig::Side2DCamera side;
    static camrig::Side2DSettings sideSettings;

    const u32 steps = demo.begin(window, "Ready-made controls for the engine's cameras: hold and move to turn around a character, zoom, or follow one from the side. Only the picture; the "
                                         "game's rules never see the camera.");
    if (demo.restarted()) {
        time = 0.0f, walking = true, wall = false;
        orbitSettings = {}, sideSettings = {}, arm = {};
        arm.distance = 11.0f, arm.pitch = 22.0f, arm.yaw = 25.0f, arm.maxDistance = 25.0f, arm.minDistance = 3.0f;
        brain = {};
        brain.setFallback(arm);
        side.reset();
    }

    demo.beginMain();
    const auto c = demo.canvas("##view", 0.0f, ImGui::GetContentRegionAvail().x * 0.56f);
    const ImU32 text = ImGui::GetColorU32(ImGuiCol_Text), dim = ImGui::GetColorU32(ImGuiCol_TextDisabled), faint = ImGui::GetColorU32(ImGuiCol_TextDisabled, 0.35f);
    const ImU32 hero = ImGui::GetColorU32(mkkit::accentHover());
    if (mode == 0) {
        Vec2 drag;
        f32 wheel = 0.0f;
        if (c.held) drag = {ImGui::GetIO().MouseDelta.x, ImGui::GetIO().MouseDelta.y};
        if (c.hovered) wheel = ImGui::GetIO().MouseWheel, ImGui::SetItemKeyOwner(ImGuiKey_MouseWheelY);
        Vec3 target;
        for (u32 i = 0; i < steps; ++i) (void)demo.nextTick(), time += walking ? 1.0f / 60.0f : 0.0f;
        target = {std::sin(time * 0.6f) * 3.0f, 0.0f, std::cos(time * 0.6f) * 2.0f};
        // In a game OrbitControl::control reads the "orbit", "look" and "zoom" input actions; here the mouse on this picture stands in for them
        mealkit::camera::BrainInput in = orbit.take(static_cast<f32>(window.dt), &target, 60.0f);
        in.look = {drag.x * orbitSettings.sensitivity, drag.y * orbitSettings.sensitivity};
        in.zoom = -wheel * orbitSettings.zoomStep;
        in.ray = [](Vec3 from, Vec3 to, f32& fraction) { return wall && enters(kWall, from, to, fraction); };
        brain.update(in);
        const Eye eye{brain.pose(), c};
        for (int i = -10; i <= 10; i += 2) {
            const f32 g = static_cast<f32>(i);
            eye.line({g, 0, -10}, {g, 0, 10}, faint), eye.line({-10, 0, g}, {10, 0, g}, faint);
        }
        for (const Box& b : kBoxes) eye.box(b, dim);
        if (wall) eye.box(kWall, IM_COL32(224, 176, 64, 255));
        eye.box({target + Vec3{0, 0.9f, 0}, {0.35f, 0.9f, 0.35f}}, hero);
        const Vec3 back = eye.pose.position - (target + Vec3{0, arm.height, 0});
        char words[64];
        std::snprintf(words, sizeof(words), "%.1f m away", static_cast<double>(std::sqrt(mealkit::lengthSq(back))));
        c.draw->AddText(c(10, 8), dim, words);
    } else {
        Vec3 target;
        for (u32 i = 0; i < steps; ++i) {
            (void)demo.nextTick();
            time += walking ? 1.0f / 60.0f : 0.0f;
            const f32 x = std::sin(time * 0.7f) * 24.0f;
            target = {x, std::fabs(std::sin(time * 3.0f)) * 3.0f, 0};
            side.update(&target, 1.0f / 60.0f, sideSettings);
        }
        target = {std::sin(time * 0.7f) * 24.0f, std::fabs(std::sin(time * 3.0f)) * 3.0f, 0};
        // The whole level, and the part the camera shows
        const f32 px = c.size.x / 76.0f;
        const auto at = [&](f32 x, f32 y) { return c(c.size.x * 0.5f + x * px, c.size.y * 0.72f - y * px); };
        c.draw->AddRectFilled(at(-38, 0), at(38, -8), demo.solid());
        for (int i = 0; i < 6; ++i) {
            const f32 x = static_cast<f32>(i) * 12.0f - 31.0f, y = 4.0f + static_cast<f32>(i % 3) * 3.0f;
            c.draw->AddRectFilled(at(x, y), at(x + 6.0f, y - 0.8f), dim);
        }
        c.draw->AddRectFilled(at(target.x - 0.7f, target.y + 2.0f), at(target.x + 0.7f, target.y), hero, 2.0f);
        const Vec3 view = side.position();
        const f32 h = std::clamp(sideSettings.halfHeight, sideSettings.minHalfHeight, sideSettings.maxHalfHeight), w = h * 16.0f / 9.0f;
        c.draw->AddRect(at(view.x - w, view.y + h), at(view.x + w, view.y - h), text, 0.0f, 0, 2.0f);
        c.draw->AddText(ImVec2(at(view.x - w, view.y + h).x + 6.0f, at(view.x - w, view.y + h).y + 4.0f), text, "what the player sees");
    }
    demo.endCanvas(c);
    demo.endMain();

    demo.beginSide();
    demo.section("Camera");
    demo.choice("Around a character (3D)", &mode, 0);
    demo.choice("From the side (2D)", &mode, 1);
    demo.section("Settings");
    ImGui::PushItemWidth(-FLT_MIN);
    if (mode == 0) {
        ImGui::SliderFloat("##sensitivity", &orbitSettings.sensitivity, 0.001f, 0.02f, "turns %.3f per pixel");
        ImGui::SliderFloat("##zoom", &orbitSettings.zoomStep, 0.1f, 3.0f, "zooms %.1f m a step");
        mkkit::checkbox("A wall behind the character", &wall);
    } else {
        if (ImGui::SliderFloat("##height", &sideSettings.halfHeight, sideSettings.minHalfHeight, sideSettings.maxHalfHeight, "shows %.0f m up and down")) side.reset();
        ImGui::SliderFloat("##sharpness", &sideSettings.followSharpness, 0.0f, 20.0f, sideSettings.followSharpness > 0.0f ? "catches up at %.1f" : "no lag");
        ImGui::SliderFloat("##above", &sideSettings.followHeight, -4.0f, 8.0f, "looks %.1f m above");
    }
    ImGui::PopItemWidth();
    mkkit::checkbox("The character moves", &walking);
    demo.endSide();

    if (mode == 0)
        demo.lookFor({{"Drag in the picture, turn the wheel", "The camera turns around the character and comes closer."},
                      {"Turn on the wall and look from behind it", "The camera is pulled in front of the wall."}});
    else
        demo.lookFor({{"Lower the catch-up", "The camera trails behind and smooths the jumps out."}, {"Set it to 0", "It is locked to the character."}});
    demo.code("camrig::OrbitControl orbit;                                      // view only, in your GameSession\n"
              "orbit.control(ctx.window, ctx.actions, settings);                // reads \"orbit\", \"look\", \"turn\", \"zoom\"\n"
              "mealkit::camera::BrainInput in = orbit.take(dt, &pawnPosition, fov);\n"
              "brain.update(in);\n"
              "\n"
              "camrig::Side2DCamera side;                                       // or, in a 2D game\n"
              "side.control(ctx.actions, settings2d);\n"
              "side.update(&pawnPosition, dt, settings2d);\n"
              "side.apply(viewport, settings2d, frame);");
}
