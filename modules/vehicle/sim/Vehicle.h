// Vendored copy of module-vehicle 0.2.0; change it in that repo (tools\module.ps1 update), not here.
#pragma once

#include "mealkit/core/DetMath.h"
#include "mealkit/core/Reflect.h"
#include "mealkit/physics/PhysicsWorld.h"

// Cars and motorbikes (docs/index.md): one dynamic box body, held up and pushed by wheels that are rays, not bodies. Each tick drive() casts
// their rays, works out the spring, the engine, the brakes and the sideways grip of every tire, and changes the body's velocity; the
// physics step then moves it. The body lives in the PhysicsWorld; Car (in a Pool item or WorldState) holds the rest.
// Determinism: only + - * / and sqrt, detSin and detCos, wheels always in the order 0 to 3. Call drive() for cars in Pool order.
// Directions as everywhere in the engine: +z is forward, +x right, +y up. Wheels: 0 front left, 1 front right, 2 rear left, 3 rear right.
// A motorbike (Tuning::twoWheels) uses wheel 0 in front and 2 behind, both in the middle, and is kept up by a rider who leans into turns.
namespace vehicle {

using mealkit::f32;
using mealkit::Quat;
using mealkit::u32;
using mealkit::u8;
using mealkit::Vec3;
using mealkit::physics::BodyId;
using mealkit::physics::PhysicsWorld;

inline constexpr u32 kWheels = 4;

MEALKIT_ENUM(Drivetrain, u8, Rear, Front, All)

// The numbers of one kind of car: a field of the game's tuning, or a table row for several kinds
MEALKIT_STRUCT(Tuning) {
    MEALKIT_FIELD(Vec3, halfSize, (Vec3{0.9f, 0.35f, 2.0f}), "Half size of the body (m)");
    MEALKIT_FIELD(f32, mass, 1200.0f, "Mass (kg)|range=50..20000");
    MEALKIT_FIELD(f32, topSpeed, 30.0f, "Top speed (m/s)|range=1..100");
    MEALKIT_FIELD(f32, reverseSpeed, 8.0f, "Top speed backwards (m/s)|range=0..50");
    MEALKIT_FIELD(f32, acceleration, 9.0f, "Acceleration from standing (m/s2)|range=0..50");
    MEALKIT_FIELD(f32, braking, 14.0f, "Braking (m/s2)|range=0..50");
    MEALKIT_FIELD(f32, coasting, 1.0f, "Slowing down without gas (m/s2)|range=0..20");
    MEALKIT_FIELD(Drivetrain, drive, Drivetrain::Rear, "Driven wheels");
    MEALKIT_FIELD(f32, steering, 0.6f, "Steering angle when slow (radians)|range=0..1.2");
    MEALKIT_FIELD(f32, fastSteering, 0.12f, "Steering angle at top speed (radians)|range=0..1.2");
    MEALKIT_FIELD(f32, steeringTime, 0.2f, "Time from straight to full steering (s)|range=0..2");
    MEALKIT_FIELD(f32, grip, 1.6f, "Tire grip (1: a normal road car)|range=0..5");
    MEALKIT_FIELD(f32, rearGrip, 1.0f, "Rear grip compared with the front (above 1: runs wide instead of spinning around)|range=0.5..2");
    MEALKIT_FIELD(f32, handbrakeGrip, 0.45f, "Share of the rear grip left with the handbrake|range=0..1");
    MEALKIT_FIELD(f32, wheelRadius, 0.36f, "Wheel radius (m)|range=0.05..3");
    MEALKIT_FIELD(f32, axleFront, 1.3f, "Front axle, ahead of the middle (m)");
    MEALKIT_FIELD(f32, axleRear, 1.3f, "Rear axle, behind the middle (m)");
    MEALKIT_FIELD(f32, wheelSide, 0.8f, "Wheels, out from the middle (m)");
    MEALKIT_FIELD(f32, mountHeight, 0.0f, "Height of the wheel mounts from the middle of the body (m)");
    MEALKIT_FIELD(f32, travel, 0.4f, "Suspension length, hanging free (m)|range=0.05..3");
    MEALKIT_FIELD(f32, springFrequency, 1.8f, "Suspension stiffness (Hz: soft 1, hard 3)|range=0.5..6");
    MEALKIT_FIELD(f32, springDamping, 0.6f, "Suspension damping (0: keeps bouncing, 1: none)|range=0..2");
    MEALKIT_FIELD(f32, rollResistance, 0.7f, "Leaning in turns that is held back (0: heels far over, 1: stays flat)|range=0..1");
    MEALKIT_FIELD(bool, twoWheels, false, "Motorbike: one wheel in front and one behind");
    MEALKIT_FIELD(f32, lean, 0.75f, "Motorbike: farthest lean into a turn (radians)|range=0..1");
    MEALKIT_FIELD(f32, balance, 8.0f, "Motorbike: how fast the rider leans and comes back up (1/s)|range=0..20");
    MEALKIT_FIELD(mealkit::Ticks, recoverAfter, mealkit::Ticks::seconds(2.0f), "Turns itself over after lying still this long (s, 0: never)");
};

// What the driver wants this tick, -1 to 1 and 0 to 1
struct Input {
    f32 throttle = 0.0f; // forward and back. Against the way it rolls it brakes, then drives off
    f32 steer = 0.0f;    // right is positive
    bool handbrake = false;
};

MEALKIT_STRUCT(Wheel) {
    MEALKIT_FIELD(bool, grounded, false, "On the ground");
    MEALKIT_FIELD(bool, sliding, false, "The tire has lost its grip");
    MEALKIT_FIELD(f32, length, 0.0f, "Suspension length now (m)");
    MEALKIT_FIELD(f32, turned, 0.0f, "How far the wheel has rolled (radians, 0 to 2 pi)");
};

MEALKIT_STRUCT(Car) {
    MEALKIT_FIELD(BodyId, body, mealkit::physics::kInvalidBody, "Body");
    MEALKIT_FIELD(f32, steer, 0.0f, "Steering angle now (radians)");
    MEALKIT_FIELD(f32, speed, 0.0f, "Speed along the car (m/s, back is negative)");
    MEALKIT_FIELD(u32, airTicks, 0, "Ticks since a wheel last touched the ground");
    MEALKIT_FIELD(u32, stuckTicks, 0, "Ticks it has been lying still, turned over");
    MEALKIT_ARRAY(Wheel, kWheels, wheels, "Wheels");
};

// What happened in this drive() call, for feedback and rules
struct DriveResult {
    u32 landedAfter = 0; // came down after this many ticks in the air (0: didn't land now)
    bool recovered = false;
};

namespace detail {

inline f32 clamp(f32 v, f32 low, f32 high) { return v < low ? low : v > high ? high : v; }
inline f32 absolute(f32 v) { return v < 0.0f ? -v : v; }
inline f32 toward(f32 from, f32 to, f32 by) { return from < to ? (from + by < to ? from + by : to) : (from - by > to ? from - by : to); }
inline Quat inverse(Quat q) { return {-q.x, -q.y, -q.z, q.w}; }

// The moving body's velocities while the tires push on it, and its mass and inertia (a solid box, as the physics engine has it)
struct Motion {
    Vec3 center, velocity, spin;
    Quat rotation;
    f32 inverseMass = 0.0f;
    Vec3 inverseInertia; // about the body's own axes

    Vec3 turn(Vec3 torque) const { // inverse inertia times a world vector
        const Vec3 local = rotate(inverse(rotation), torque);
        return rotate(rotation, Vec3{local.x * inverseInertia.x, local.y * inverseInertia.y, local.z * inverseInertia.z});
    }
    Vec3 velocityAt(Vec3 point) const { return velocity + cross(spin, point - center); }
    // How much mass, felt at `point`, an impulse along `direction` given at `at` moves
    f32 massAt(Vec3 point, Vec3 at, Vec3 direction) const {
        return 1.0f / (inverseMass + dot(cross(point - center, direction), turn(cross(at - center, direction))));
    }
    void push(Vec3 point, Vec3 impulse) {
        velocity += impulse * inverseMass;
        spin += turn(cross(point - center, impulse));
    }
};

inline Vec3 mount(const Tuning& t, u32 wheel) {
    if (t.twoWheels) return {0.0f, t.mountHeight, wheel < 2 ? t.axleFront : -t.axleRear};
    return {wheel % 2 ? t.wheelSide : -t.wheelSide, t.mountHeight, wheel < 2 ? t.axleFront : -t.axleRear};
}

inline bool used(const Tuning& t, u32 wheel) { return !t.twoWheels || wheel % 2 == 0; }

inline bool driven(const Tuning& t, u32 wheel) {
    return t.drive == Drivetrain::All || (wheel < 2) == (t.drive == Drivetrain::Front);
}

// The spin that leans a motorbike to where its rider wants it: into the turn as far as the turn needs, upright on a straight and in the
// air. Only the turning about its own length is set. A bike that is over by more than 60 degrees has fallen: nobody holds it any more
inline Vec3 balanced(const Tuning& t, const Motion& before, Vec3 spin, f32 speed, bool grounded, f32 gravity) {
    const Vec3 ahead = rotate(before.rotation, Vec3{0, 0, 1}), above = rotate(before.rotation, Vec3{0, 1, 0});
    const Vec3 flat{ahead.z, 0.0f, -ahead.x}; // to the right, level
    const f32 across = std::sqrt(flat.x * flat.x + flat.z * flat.z);
    if (above.y < 0.5f || across < 0.1f) return spin; // const-ok: fallen, or standing on a wheel
    const f32 most = mealkit::detSin(t.lean) / mealkit::detCos(t.lean);
    const f32 needed = grounded && gravity > 0.0f ? clamp(speed * spin.y / gravity, -most, most) : 0.0f; // the turn's pull compared with the weight
    const Vec3 wanted = normalize(Vec3{0, 1, 0} + flat * (needed / across));
    const f32 off = dot(cross(above, wanted), ahead); // sine of the angle still to go
    return spin + ahead * (off * t.balance - dot(spin, ahead));
}

} // namespace detail

inline u32 wheelCount(const Tuning& t) { return t.twoWheels ? 2 : kWheels; }
inline Vec3 forward(Quat rotation) { return rotate(rotation, Vec3{0, 0, 1}); }
inline Vec3 up(Quat rotation) { return rotate(rotation, Vec3{0, 1, 0}); }

// Height of the body's middle above flat ground when the car stands on it
inline f32 restHeight(const Tuning& t, f32 gravity) {
    const f32 stiffness = 2.0f * mealkit::kDetPi * t.springFrequency;
    const f32 sag = gravity / (stiffness * stiffness);
    return t.wheelRadius + t.travel - (sag < t.travel ? sag : t.travel) - t.mountHeight;
}

// Makes the body with its middle at `position`, facing yaw (0 is +z). desc options beyond these are the game's own: change them on
// the returned car's body, or make the body yourself (a box of halfSize and mass that never sleeps) and set car.body.
inline Car spawn(PhysicsWorld& physics, const Tuning& t, Vec3 position, f32 yaw) {
    mealkit::physics::BodyDesc desc;
    desc.position = position;
    desc.rotation = mealkit::detYawQuat(yaw);
    desc.mass = t.mass;
    desc.friction = 0.2f; // const-ok: the body itself scrapes along walls; the tires do the gripping
    desc.linearDamping = 0.0f;
    desc.allowSleep = false; // the tires hold it up every tick, so it is never at rest for the physics engine
    Car car;
    car.body = physics.createBox(t.halfSize, desc);
    for (Wheel& w : car.wheels) w.length = t.travel;
    return car;
}

inline void remove(PhysicsWorld& physics, Car& car) {
    if (car.body != mealkit::physics::kInvalidBody) physics.destroy(car.body);
    car = {};
}

// Puts it upright where it is, facing the same way, standing still a little above its place
inline void recover(PhysicsWorld& physics, Car& car, const Tuning& t) {
    const Vec3 ahead = forward(physics.rotation(car.body));
    const bool vertical = ahead.x * ahead.x + ahead.z * ahead.z < 0.0001f; // const-ok: straight up or down has no yaw
    physics.setTransform(car.body, physics.position(car.body) + Vec3{0, t.wheelRadius + t.travel, 0},
                         mealkit::detYawQuat(vertical ? 0.0f : mealkit::detAtan2(ahead.x, ahead.z)));
    physics.setLinearVelocity(car.body, {});
    physics.setAngularVelocity(car.body, {});
    car.stuckTicks = 0;
    car.airTicks = 0;
}

// One tick, before PhysicsWorld::step. gravity is the world's, downwards (m/s2, 9.81). dt is the tick length.
inline DriveResult drive(PhysicsWorld& physics, Car& car, const Tuning& t, Input input, f32 gravity, f32 dt) {
    DriveResult result;
    if (car.body == mealkit::physics::kInvalidBody) return result;
    input.throttle = detail::clamp(input.throttle, -1.0f, 1.0f);
    input.steer = detail::clamp(input.steer, -1.0f, 1.0f);

    detail::Motion m;
    m.center = physics.position(car.body);
    m.rotation = physics.rotation(car.body);
    m.velocity = physics.linearVelocity(car.body);
    m.spin = physics.angularVelocity(car.body);
    m.inverseMass = 1.0f / t.mass;
    const Vec3 h = t.halfSize;
    const f32 third = t.mass / 3.0f; // const-ok: inertia of a solid box, from half sizes
    m.inverseInertia = {1.0f / (third * (h.y * h.y + h.z * h.z)), 1.0f / (third * (h.x * h.x + h.z * h.z)), 1.0f / (third * (h.x * h.x + h.y * h.y))};
    const Vec3 ahead = forward(m.rotation), above = up(m.rotation);
    car.speed = dot(m.velocity, ahead);
    const Vec3 fall{0, -gravity * dt, 0}; // what the physics step adds after us: the tires hold against it, or a parked car creeps

    // Steering: less of it at speed, and it takes time to turn the wheel
    const f32 fast = detail::clamp(detail::absolute(car.speed) / t.topSpeed, 0.0f, 1.0f);
    const f32 most = mealkit::lerp(t.steering, t.fastSteering, fast);
    const f32 turnBy = t.steeringTime > 0.0f ? t.steering * dt / t.steeringTime : t.steering * 2.0f;
    car.steer = detail::toward(car.steer, most * input.steer, turnBy);
    const Quat steerTurn = mealkit::detQuatFromAxisAngle(above, car.steer);

    // The springs first, all from the same velocities: how hard each tire is pressed on the ground decides its grip
    struct Contact {
        Vec3 point, normal;
        f32 load = 0.0f; // impulse of this tick
    } contact[kWheels];
    const f32 quarter = t.mass / static_cast<f32>(wheelCount(t)); // what each wheel carries
    const f32 omega = 2.0f * mealkit::kDetPi * t.springFrequency;
    const f32 stiffness = quarter * omega * omega, damping = 2.0f * quarter * t.springDamping * omega;
    const f32 reach = t.travel + t.wheelRadius;
    u32 grounded = 0;
    for (u32 i = 0; i < kWheels; ++i) {
        if (!detail::used(t, i)) continue;
        Wheel& w = car.wheels[i];
        const Vec3 from = m.center + rotate(m.rotation, detail::mount(t, i));
        mealkit::physics::RayHit hit;
        w.grounded = physics.castRay(from, above * -reach, hit, car.body) && dot(hit.normal, above) > 0.2f; // const-ok: not a wall
        w.sliding = false;
        w.length = w.grounded ? detail::clamp(hit.fraction * reach - t.wheelRadius, 0.0f, t.travel) : t.travel;
        if (!w.grounded) continue;
        ++grounded;
        Contact& c = contact[i];
        c.point = from - above * (hit.fraction * reach);
        c.normal = hit.normal;
        // Implicit spring (the force the spring will have at the end of the tick), stable however stiff it is set
        const f32 closing = -dot(m.velocityAt(c.point) + fall, c.normal);
        const f32 squeezed = reach - hit.fraction * reach; // past `travel` too, so a hard landing pushes back harder
        const f32 force = (stiffness * (squeezed + closing * dt) + damping * closing) / (1.0f + (damping * dt + stiffness * dt * dt) / quarter);
        c.load = force > 0.0f ? force * dt : 0.0f;
    }
    detail::Motion pushed = m;
    f32 load = 0.0f, drivenLoad = 0.0f;
    for (u32 i = 0; i < kWheels; ++i) {
        if (!car.wheels[i].grounded) continue;
        pushed.push(contact[i].point, contact[i].normal * contact[i].load);
        load += contact[i].load;
        if (detail::driven(t, i)) drivenLoad += contact[i].load;
    }

    // Then the tires, again all from the velocities before any push, so left and right act alike and a parked car stays where it is (the
    // springs alone would tilt it a little within the tick)
    const bool against = input.throttle * car.speed < 0.0f && detail::absolute(car.speed) > 0.5f; // const-ok: slower than this counts as standing
    const f32 limit = input.throttle >= 0.0f ? t.topSpeed : t.reverseSpeed;
    const f32 left = limit > 0.0f ? 1.0f - detail::clamp(car.speed * (input.throttle >= 0.0f ? 1.0f : -1.0f) / limit, 0.0f, 1.0f) : 0.0f;
    // Pulls fully up to about 3/4 of the top speed, then less
    const f32 pull = against ? 0.0f : input.throttle * t.acceleration * detail::clamp(left * 4.0f, 0.0f, 1.0f); // const-ok: shape of the curve
    detail::Motion out = pushed;
    for (u32 i = 0; i < kWheels; ++i) {
        if (!detail::used(t, i)) continue;
        Wheel& w = car.wheels[i];
        const bool rear = i >= 2;
        const bool locked = rear && input.handbrake;
        const Vec3 facing = rear ? ahead : rotate(steerTurn, ahead);
        if (w.grounded) {
            const Contact& c = contact[i];
            const Vec3 side = normalize(cross(c.normal, facing));
            const Vec3 along = cross(side, c.normal);
            const Vec3 v = m.velocityAt(c.point) + fall;

            // Sideways: stop the slide, a wheel's share of the car each, less where that would swing the car around too far. The push acts nearer to the middle's height than the
            // ground is, so turns lean the car less
            const Vec3 at = c.point + c.normal * (dot(m.center - c.point, c.normal) * (t.twoWheels ? 1.0f : t.rollResistance));
            const f32 swing = m.massAt(c.point, at, side) * 0.65f; // const-ok: stable for wheels anywhere under the body
            const f32 across = -dot(v, side) * (quarter < swing ? quarter : swing);
            // Along: the engine, or braking that stops the roll but never turns it around. Shared by how hard each tire is pressed down,
            // so the axle that lifts doesn't waste its part
            const f32 rolling = dot(v, along);
            f32 want = detail::driven(t, i) && drivenLoad > 0.0f ? pull * t.mass * dt * (c.load / drivenLoad) : 0.0f;
            const f32 slowing = against ? t.braking * detail::absolute(input.throttle) : input.throttle == 0.0f ? t.coasting : 0.0f;
            const bool parked = input.throttle == 0.0f && detail::absolute(car.speed) < 1.0f; // almost standing: the brakes hold it on a slope
            f32 brake = load > 0.0f ? (parked ? t.braking : slowing) * t.mass * dt * (c.load / load) : 0.0f;
            if (locked) {
                brake = t.braking * t.mass * dt * (t.twoWheels ? 1.0f : 0.5f); // the rear wheels do all of it
                want = 0.0f;
            }
            want += detail::clamp(-rolling * quarter, -brake, brake);

            // Together no more than the grip: a tire that spins or locks also lets go sideways
            const f32 hold = t.grip * (rear ? t.rearGrip : 1.0f) * (locked ? t.handbrakeGrip : 1.0f) * c.load;
            const f32 asked = std::sqrt(across * across + want * want);
            const f32 share = asked > hold ? hold / asked : 1.0f;
            w.sliding = share < 0.9f && asked > 0.0f; // const-ok: a little over the limit is normal in a turn

            // A short, high motorbike would stand on one wheel at every push of its engine or brakes
            out.push(t.twoWheels ? c.point + (at - c.point) * t.rollResistance : c.point, along * (want * share));
            out.push(at, side * (across * share));
            if (!locked) w.turned += rolling * dt / t.wheelRadius;
        } else if (!locked) {
            w.turned += car.speed * dt / t.wheelRadius; // keeps turning in the air
        }
        const f32 round = 2.0f * mealkit::kDetPi;
        w.turned -= round * static_cast<f32>(static_cast<mealkit::i32>(w.turned / round));
        if (w.turned < 0.0f) w.turned += round;
    }
    if (t.twoWheels) out.spin = detail::balanced(t, m, grounded ? out.spin : m.spin, car.speed, grounded > 0, gravity);
    if (t.twoWheels && !grounded) physics.setAngularVelocity(car.body, out.spin);
    if (grounded) {
        physics.setLinearVelocity(car.body, out.velocity);
        physics.setAngularVelocity(car.body, out.spin);
        if (car.airTicks > 1) result.landedAfter = car.airTicks;
        car.airTicks = 0;
    } else {
        ++car.airTicks;
    }

    // Lying on its side or roof without moving
    const bool lying = above.y < 0.5f && lengthSq(m.velocity) < 0.25f && lengthSq(m.spin) < 0.25f; // const-ok: more than 60 degrees over, as good as still
    car.stuckTicks = lying ? car.stuckTicks + 1 : 0;
    if (t.recoverAfter.value && car.stuckTicks >= t.recoverAfter.value) {
        recover(physics, car, t);
        result.recovered = true;
    }
    return result;
}

} // namespace vehicle
