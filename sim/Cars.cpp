// Cars (source module modules/vehicle): getting in and out, driving, falling out of the arena. The module does the wheels; here is what a
// car means in this game. A driver keeps its Pawn (health, effects, score) but has no body of its own until it gets out.
#include "sim/Systems.h"

#include <cmath>

namespace sandbox {
namespace {

f32 gravityDown(const World& world) { return -world.tuning.gravity.y; }

Vec3 homePosition(const World& world, const Car& car) {
    return car.home + Vec3{0.0f, vehicle::restHeight(world.tuning.car, gravityDown(world)), 0.0f};
}

// Where a driver's body center is: low in the car, so the legs are inside it
Vec3 seatOf(const World& world, const Car& car) {
    return car.position + rotate(car.rotation, Vec3{0.0f, world.tuning.pawnHalfHeight - world.tuning.car.halfSize.y, 0.0f});
}

void sendHome(World& world, Car& car) {
    world.physics.setTransform(car.drive.body, homePosition(world, car), mealkit::detYawQuat(car.homeYaw));
    world.physics.setLinearVelocity(car.drive.body, {});
    world.physics.setAngularVelocity(car.drive.body, {});
    car.drive.airTicks = car.drive.stuckTicks = 0;
}

// The closest car without a driver within reach (ties: the first slot)
Id<Car> nearestCar(const World& world, const Vec3& from) {
    Id<Car> best;
    f32 bestDist2 = world.tuning.carReach * world.tuning.carReach;
    for (auto [id, car] : world.state.cars) {
        const f32 dist2 = mealkit::lengthSq(car.position - from);
        if (world.state.pawns.alive(car.driver) || dist2 >= bestDist2) continue;
        best = id;
        bestDist2 = dist2;
    }
    return best;
}

// A free place beside the car, else on top of it: left, right, behind, ahead
Vec3 exitPosition(const World& world, const Car& car) {
    const Tuning& t = world.tuning;
    const Vec3 ahead = vehicle::forward(car.rotation);
    const f32 flat = std::sqrt(ahead.x * ahead.x + ahead.z * ahead.z);
    const Vec3 forward = flat > 0.01f ? Vec3{ahead.x / flat, 0.0f, ahead.z / flat} : Vec3{0.0f, 0.0f, 1.0f}; // const-ok: standing on its nose
    const Vec3 right{forward.z, 0.0f, -forward.x};
    const f32 room = t.pawnRadius + 0.3f; // const-ok: a gap to the wheels
    const Vec3 middle = car.position + Vec3{0.0f, t.pawnHalfHeight, 0.0f};
    const f32 aside = t.car.halfSize.x + room, along = t.car.halfSize.z + room;
    for (const Vec3& to : {right * -aside, right * aside, forward * -along, forward * along}) {
        mealkit::physics::RayHit hit;
        const f32 reach = std::sqrt(mealkit::lengthSq(to));
        if (!world.physics.castRay(middle, to * ((reach + t.pawnRadius) / reach), hit, car.drive.body)) return middle + to;
    }
    return middle + Vec3{0.0f, t.pawnHalfHeight, 0.0f};
}

} // namespace

const Car* playerCar(const WorldState& state, u32 slot) {
    const Pawn* pawn = playerPawn(state, slot);
    return pawn ? state.cars.get(pawn->car) : nullptr;
}

const Car* carInReach(const World& world, u32 slot) {
    const Pawn* pawn = playerPawn(world.state, slot);
    return pawn && !world.state.cars.alive(pawn->car) ? world.state.cars.get(nearestCar(world, pawn->position)) : nullptr;
}

void spawnCars(World& world) {
    WorldState& s = world.state;
    s.cars.init(static_cast<u32>(world.carSpawns.size()));
    for (const World::CarSpawnPoint& at : world.carSpawns) {
        Car car;
        car.home = at.position;
        car.homeYaw = at.yaw;
        car.position = homePosition(world, car);
        car.rotation = mealkit::detYawQuat(at.yaw);
        car.drive = vehicle::spawn(world.physics, world.tuning.car, car.position, at.yaw);
        s.cars.create(car);
    }
    s.cars.endTick();
}

void leaveCar(World& world, Pawn& p) {
    if (Car* car = world.state.cars.get(p.car)) car->driver = {};
    p.car = {};
}

void useCar(World& world, Id<Pawn> pawn, Pawn& p, u8 player) {
    WorldState& s = world.state;
    if (const Car* driven = s.cars.get(p.car)) {
        p.position = exitPosition(world, *driven);
        const Vec3 velocity = world.physics.linearVelocity(driven->drive.body);
        leaveCar(world, p);
        createBody(world, pawn, p, bodyOf(world, player));
        mealkit::sim::setMoverVelocity(world.physics, p.mover, velocity); // jumps off a moving car
        world.events.push(makeEvent(EventKind::CarLeave, player, p.position, 0.0f));
        return;
    }
    const Id<Car> id = nearestCar(world, p.position);
    Car* car = s.cars.get(id);
    if (!car) return;
    mealkit::sim::destroyMover(world.physics, p.mover);
    p.mover = {};
    p.car = id;
    car->driver = pawn;
    p.position = seatOf(world, *car);
    world.events.push(makeEvent(EventKind::CarEnter, player, car->position, 0.0f));
    countDeed(world, player, Deed::EnterCar, 1);
}

void driveCars(World& world) {
    WorldState& s = world.state;
    constexpr f32 kAxis = 127.0f; // const-ok: input quantization (i8 -127..127 → -1..1)
    const bool playing = matchPlaying(world);
    for (auto [id, car] : s.cars) {
        vehicle::Input input;
        const Pawn* driver = s.pawns.get(car.driver);
        const u8 player = driver ? pawnPlayer(s, *driver) : kNoPlayer;
        if (player != kNoPlayer && playing && (world.inputs[player].buttons & kButtonDrive)) {
            const GameInput& in = world.inputs[player];
            input.throttle = static_cast<f32>(in.moveZ) / kAxis;
            input.steer = static_cast<f32>(in.moveX) / kAxis;
            input.handbrake = (in.buttons & kButtonJump) != 0;
        }
        const f32 power = s.parts.value("Car", id.slot, "enginePower", 1.0f); // flow rows can change it (vehicle.boost)
        const vehicle::DriveResult r = vehicle::drive(world.physics, car.drive, vehicle::powered(world.tuning.car, power), input, gravityDown(world), world.tickDt);
        if (auto* rules = s.parts.edit<vehicle::Rules>("Car", id.slot, "vehicle")) vehicle::report(*rules, car.drive, r, world.tuning.car);
        if (r.landedAfter >= world.tuning.carJump) {
            world.events.push(makeEvent(EventKind::CarLand, player, car.position, static_cast<f32>(r.landedAfter) * world.tickDt));
            if (player != kNoPlayer) countDeed(world, player, Deed::JumpCar, 1);
        }
        if (player == kNoPlayer) continue;
        PlayerSlot& slot = s.slots[player];
        slot.driven += (car.drive.speed < 0.0f ? -car.drive.speed : car.drive.speed) * world.tickDt;
        const u32 meters = static_cast<u32>(slot.driven);
        if (meters == 0) continue;
        slot.driven -= static_cast<f32>(meters);
        countDeed(world, player, Deed::DriveMeters, meters);
    }
}

void pushCars(World& world, const Vec3& center, Id<Car> except) {
    const Tuning& t = world.tuning;
    for (auto [id, car] : world.state.cars) {
        if (id == except) continue;
        const Vec3 d = car.position - center;
        const f32 dist = std::sqrt(mealkit::lengthSq(d));
        if (dist >= t.pushRadius || dist < 1e-4f) continue; // const-ok: avoids dividing by 0
        const f32 strength = (1.0f - dist / t.pushRadius) * t.carPushed;
        world.physics.addLinearVelocity(car.drive.body, d / dist * (t.pushSpeed * strength) + Vec3{0.0f, t.pushLift * strength, 0.0f});
    }
}

// Before it does, removeFallenPawns has already taken the driver out
void recoverFallenCars(World& world) {
    for (auto [id, car] : world.state.cars)
        if (world.physics.position(car.drive.body).y < world.arenaMin.y) sendHome(world, car);
}

void resetCars(World& world) {
    for (auto [id, car] : world.state.cars) {
        if (Pawn* driver = world.state.pawns.get(car.driver)) leaveCar(world, *driver);
        sendHome(world, car);
    }
}

void senseCars(World& world) {
    WorldState& s = world.state;
    for (auto [id, car] : s.cars) {
        car.position = world.physics.position(car.drive.body);
        car.rotation = world.physics.rotation(car.drive.body);
        if (Pawn* driver = s.pawns.get(car.driver)) {
            driver->position = seatOf(world, car);
            driver->velocity = world.physics.linearVelocity(car.drive.body);
        }
    }
}

} // namespace sandbox
