// Vendored copy of module-vehicle 0.2.0; change it in that repo (tools\module.ps1 update), not here.
// A yard seen from above: the car drives after the mouse, on the engine's real physics.
#include "vehicle/sim/Vehicle.h"
#include "vehicle/view/VehicleView.h"

#include "mealkit/editor/ModuleDemo.h"

namespace {

using mealkit::f32;
using mealkit::Quat;
using mealkit::u32;
using mealkit::Vec3;

constexpr f32 kMeters = 90.0f, kDepth = 50.0f; // the yard
constexpr f32 kGravity = 9.81f;
constexpr u32 kCrates = 12, kMarks = 400;
constexpr f32 kCrate = 0.6f;
constexpr Vec3 kRamp{58, -0.4f, 25}, kRampHalf{5, 1, 3};
constexpr f32 kRampAngle = 0.22f;

struct Yard {
    mealkit::physics::PhysicsWorld physics;
    vehicle::Car car;
    mealkit::physics::BodyId crates[kCrates] = {};
    Vec3 marks[kMarks];
    u32 markCount = 0;

    void reset(const vehicle::Tuning& t) {
        physics.shutdown();
        physics.init(64, 1);
        physics.setGravity({0, -kGravity, 0});
        mealkit::physics::BodyDesc d;
        d.motion = mealkit::physics::Motion::Static;
        const auto wall = [&](Vec3 center, Vec3 half) {
            d.position = center;
            physics.createBox(half, d);
        };
        wall({kMeters / 2, -1, kDepth / 2}, {kMeters, 1, kDepth});
        wall({kMeters / 2, 2, -1}, {kMeters, 3, 1});
        wall({kMeters / 2, 2, kDepth + 1}, {kMeters, 3, 1});
        wall({-1, 2, kDepth / 2}, {1, 3, kDepth});
        wall({kMeters + 1, 2, kDepth / 2}, {1, 3, kDepth});
        d.rotation = mealkit::detQuatFromAxisAngle({0, 0, 1}, kRampAngle);
        wall(kRamp, kRampHalf);
        mealkit::physics::BodyDesc crate;
        crate.mass = 40.0f;
        for (u32 i = 0; i < kCrates; ++i) {
            crate.position = {30.0f + static_cast<f32>(i % 4) * 1.6f, kCrate, 36.0f + static_cast<f32>(i / 4) * 1.6f};
            crates[i] = physics.createBox({kCrate, kCrate, kCrate}, crate);
        }
        car = vehicle::spawn(physics, t, {12, 1.0f, 25}, mealkit::kDetHalfPi);
        markCount = 0;
    }
};

} // namespace

MEALKIT_MODULE_DEMO(vehicle_demo, "vehicle", "Drive a car or a motorbike after the mouse") {
    static mealkit::editor::ModuleDemo demo = mealkit::editor::ModuleDemo::atGameRate();
    static Yard& yard = *new Yard; // never freed: at exit the physics engine may already be gone
    const auto settings = [](bool motorbike) {
        vehicle::Tuning yard;
        yard.topSpeed = 18.0f; // the yard is small
        yard.fastSteering = 0.25f;
        if (motorbike) {
            yard.twoWheels = true;
            yard.mass = 220.0f, yard.halfSize = {0.22f, 0.3f, 0.9f}, yard.wheelRadius = 0.32f;
            yard.axleFront = yard.axleRear = 0.7f, yard.travel = 0.25f, yard.springFrequency = 2.5f;
            yard.acceleration = 11.0f, yard.steering = 0.5f, yard.rollResistance = 0.8f;
        }
        return yard;
    };
    static vehicle::Tuning t = settings(false);
    static bool handbrake = false;
    static Vec3 goal{40, 0, 25};
    static bool drive = false;
    static f32 blocked = 0.0f; // seconds against something, then below 0: seconds left to back off

    const u32 steps = demo.begin(window, "A car on four springs, or a motorbike on two. The tires decide what the engine, the brakes and the steering can do.");
    if (demo.restarted()) yard.reset(t);
    const f32 dt = 1.0f / static_cast<f32>(mealkit::reflect::tickRate());
    for (u32 i = 0; i < steps; ++i) {
        demo.nextTick();
        const Vec3 at = yard.physics.position(yard.car.body);
        const Quat turned = yard.physics.rotation(yard.car.body);
        vehicle::Input input;
        if (drive) { // toward the mouse: backwards when it is behind and near
            const Vec3 to = goal - at;
            const f32 ahead = dot(to, vehicle::forward(turned)), side = dot(to, rotate(turned, Vec3{1, 0, 0}));
            const bool back = ahead < 0.0f && ahead * ahead + side * side < 100.0f;
            input.throttle = back ? -1.0f : 1.0f;
            input.steer = mealkit::detAtan2(side, back ? -ahead : ahead) * 2.0f;
            if (blocked < 0.0f) {
                blocked = std::min(blocked + dt, 0.0f);
                input = {-1.0f, -input.steer, false};
            } else {
                blocked = vehicle::detail::absolute(yard.car.speed) < 0.5f ? blocked + dt : 0.0f;
                if (blocked > 0.7f) blocked = -1.2f;
            }
            if (ahead * ahead + side * side < 9.0f) input = {};
        }
        input.handbrake = handbrake || ImGui::GetIO().KeyShift;
        const vehicle::DriveResult r = vehicle::drive(yard.physics, yard.car, t, input, kGravity, dt);
        if (r.landedAfter > 5) demo.event("landed after %.1f s in the air", static_cast<double>(static_cast<f32>(r.landedAfter) * dt));
        if (r.recovered) demo.event("turned itself over");
        yard.physics.step(dt);
        for (u32 w = 0; w < vehicle::kWheels; ++w)
            if (yard.car.wheels[w].sliding) yard.marks[yard.markCount++ % kMarks] = vehicle::wheelPose(yard.car, t, w, at, turned).position;
    }

    // ---- The yard from above: x to the right, z down
    demo.beginMain();
    const f32 px = ImGui::GetContentRegionAvail().x / kMeters;
    const auto c = demo.canvas("##yard", 0.0f, px * kDepth);
    if (c.held) goal = {c.mouse.x / px, 0, c.mouse.y / px};
    drive = c.held;
    const auto box = [&](Vec3 center, Quat rotation, Vec3 half, ImU32 color) {
        ImVec2 corner[4];
        for (int i = 0; i < 4; ++i) {
            const Vec3 p = center + rotate(rotation, Vec3{i == 0 || i == 3 ? -half.x : half.x, 0, i < 2 ? -half.z : half.z});
            corner[i] = c(p.x * px, p.z * px);
        }
        c.draw->AddConvexPolyFilled(corner, 4, color);
    };
    const ImU32 text = ImGui::GetColorU32(ImGuiCol_Text), dim = ImGui::GetColorU32(ImGuiCol_TextDisabled);
    box(kRamp, mealkit::detQuatFromAxisAngle({0, 0, 1}, kRampAngle), kRampHalf, demo.solid());
    c.draw->AddText(c((kRamp.x - 3.0f) * px, (kRamp.z - 0.8f) * px), text, "ramp >");
    for (u32 i = 0; i < std::min(yard.markCount, kMarks); ++i) c.draw->AddCircleFilled(c(yard.marks[i].x * px, yard.marks[i].z * px), px * 0.15f, dim);
    for (const auto crate : yard.crates) box(yard.physics.position(crate), yard.physics.rotation(crate), {kCrate, kCrate, kCrate}, IM_COL32(176, 130, 84, 255));
    const Vec3 at = yard.physics.position(yard.car.body);
    const Quat turned = yard.physics.rotation(yard.car.body);
    for (u32 w = 0; w < vehicle::kWheels; ++w) {
        if (!vehicle::hasWheel(t, w)) continue;
        const vehicle::Wheel& wheel = yard.car.wheels[w];
        const vehicle::WheelPose pose = vehicle::wheelPose(yard.car, t, w, at, turned);
        const Quat flat = turned * mealkit::detYawQuat(w < 2 ? yard.car.steer : 0.0f);
        box(pose.position, flat, {0.22f, 0, t.wheelRadius * 1.4f}, wheel.sliding ? IM_COL32(230, 90, 70, 255) : wheel.grounded ? text : dim);
    }
    const f32 height = 1.0f + 0.15f * std::max(at.y - 0.7f, 0.0f); // bigger the higher it flies
    box(at, turned, t.halfSize * height, IM_COL32(110, 160, 230, 255));
    box(at + vehicle::forward(turned) * (t.halfSize.z * 0.35f), turned, Vec3{t.halfSize.x * 0.8f, 0, t.halfSize.z * 0.2f} * height, IM_COL32(40, 60, 90, 255));
    if (drive) c.draw->AddCircle(c(goal.x * px, goal.z * px), px, text);
    demo.endCanvas(c);
    char words[64];
    std::snprintf(words, sizeof(words), "%.0f km/h", static_cast<double>(vehicle::kmPerHour(yard.car)));
    demo.bar(vehicle::speedRatio(yard.car, t), words);
    demo.endMain();

    demo.beginSide();
    demo.section("Drive");
    int bike = t.twoWheels ? 1 : 0;
    demo.choice("A car", &bike, 0);
    demo.choice("A motorbike", &bike, 1);
    if ((bike == 1) != t.twoWheels) {
        t = settings(bike == 1);
        yard.reset(t);
    }
    demo.section("Settings (used at once)");
    ImGui::PushItemWidth(-FLT_MIN);
    ImGui::SliderFloat("##top", &t.topSpeed, 5.0f, 50.0f, "top speed %.0f m/s");
    ImGui::SliderFloat("##acceleration", &t.acceleration, 1.0f, 30.0f, "acceleration %.0f m/s2");
    ImGui::SliderFloat("##grip", &t.grip, 0.1f, 4.0f, "grip %.1f");
    ImGui::SliderFloat("##handbrakegrip", &t.handbrakeGrip, 0.0f, 1.0f, "handbrake leaves %.2f of it");
    ImGui::SliderFloat("##steering", &t.steering, 0.1f, 1.0f, "steering %.2f rad");
    ImGui::SliderFloat("##fast", &t.fastSteering, 0.02f, 1.0f, "at top speed %.2f rad");
    ImGui::SliderFloat("##roll", &t.rollResistance, 0.0f, 1.0f, "stays flat %.2f");
    ImGui::PopItemWidth();
    int driven = static_cast<int>(t.drive);
    demo.choice("Rear wheel drive", &driven, static_cast<int>(vehicle::Drivetrain::Rear));
    demo.choice("Front wheel drive", &driven, static_cast<int>(vehicle::Drivetrain::Front));
    demo.choice("All wheel drive", &driven, static_cast<int>(vehicle::Drivetrain::All));
    t.drive = static_cast<vehicle::Drivetrain>(driven);
    mkkit::checkbox("Handbrake (or hold Shift)", &handbrake);
    demo.endSide();

    demo.lookFor({{"Hold the mouse button in the yard", "The car drives there. Let go and it rolls out, then its brakes hold it."},
                  {"Drive fast, then turn with Shift held", "The rear tires let go (red) and leave marks: a drift."},
                  {"Drive over the ramp from its low side", "In the air the engine and the steering do nothing."},
                  {"Take the motorbike through a fast turn", "It leans in as far as the turn needs, which narrows it from above."},
                  {"Set the grip to 0.3", "Everything takes longer: speeding up, turning and stopping."}});
    demo.events();
    demo.code("MEALKIT_FIELD(vehicle::Car, car, {}, \"Car\");                          // in your Pool item\n"
              "\n"
              "pawn.car = vehicle::spawn(physics, t.car, position, yaw);\n"
              "vehicle::drive(physics, pawn.car, t.car, {move.y, move.x, jumpHeld}, gravity, dt);   // each tick in Pool order, before physics.step");
}
