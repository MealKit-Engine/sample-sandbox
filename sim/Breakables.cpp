// Things that break (engine mealkit/sim/Fracture.h): the scene's Breakable objects. Impacts and pushes wear them down, then they fall into the pieces of
// their model, which lie in everyone's match for a while.
#include "sim/Systems.h"

#include "mealkit/asset/Fracture.h"
#include "mealkit/core/Log.h"

#include <algorithm>
#include <cmath>

namespace sandbox {

namespace sim = mealkit::sim;

// In scene order. Each model once as a shape, however many objects have it
void createBreakables(World& world, const mealkit::scene::Scene& level, mealkit::asset::ModelCache& models) {
    world.breakShapes.clear();
    world.breakSpots.clear();
    for (const mealkit::scene::Entity& e : level.entities) {
        if (!e.is<Breakable>()) continue;
        const mealkit::asset::Model* model = e.model.empty() ? nullptr : models.get(e.model);
        if (!model || model->pieces.empty()) {
            MEALKIT_WARN("%s: a Breakable needs a model with pieces (Blender add-on, Cut into Pieces) - it is not there", e.name.c_str());
            continue;
        }
        const Breakable def = mealkit::scene::readObject<Breakable>(e);
        World::BreakSpot spot{e.id, e.position, e.rotation, e.scale, def.toughness, def.moves, 0, {}, e.color};
        const auto same = std::find_if(world.breakSpots.begin(), world.breakSpots.end(), [&](const World::BreakSpot& s) { return s.model == e.model; });
        if (same != world.breakSpots.end()) {
            spot.shape = same->shape;
        } else {
            spot.shape = static_cast<u32>(world.breakShapes.size());
            world.breakShapes.push_back(mealkit::asset::breakShape(*model));
        }
        spot.model = e.model;
        world.breakSpots.push_back(spot);
    }
    world.state.breakables.init(static_cast<u32>(world.breakSpots.size()));
    world.state.pieces.init(world.breakSpots.empty() ? 0 : sim::breakPieceCapacity(world.tuning.breaking));
    for (const World::BreakSpot& s : world.breakSpots) { // slot = index in breakSpots
        sim::Breakable b;
        b.entity = s.entity;
        b.shape = s.shape;
        b.position = s.position;
        b.rotation = s.rotation;
        b.scale = s.scale;
        b.toughness = s.toughness;
        b.moves = s.moves;
        sim::createBreakable(world.physics, world.state.breakables, b, world.breakShapes, world.tuning.breaking);
    }
    world.state.breakables.endTick();
}

// A push shoves the loose ones and all pieces like boxes, and wears down what it reaches: as hard as the shove at the nearest point of the thing
void pushBreakables(World& world, const Vec3& center) {
    const Tuning& t = world.tuning;
    const auto shove = [&](mealkit::physics::BodyId body, f32 strength, Vec3 dir) {
        world.physics.addLinearVelocity(body, dir * (t.pushSpeed * strength) + Vec3{0.0f, t.pushLift * strength, 0.0f});
        world.physics.setAngularVelocity(body, world.physics.angularVelocity(body) + Vec3{dir.z, 0.0f, -dir.x} * (t.pushSpin * strength));
    };
    const auto reach = [&](Vec3 at, Vec3& dir) { // 1 beside the pusher .. 0 at the range
        const Vec3 d = at - center;
        const f32 dist = mealkit::length(d);
        dir = dist > 1e-4f ? d / dist : Vec3{0.0f, 1.0f, 0.0f}; // const-ok: threshold to avoid dividing by 0
        return 1.0f - dist / t.pushRadius;
    };
    for (auto [id, b] : world.state.breakables) {
        if (b.broken || b.body == mealkit::physics::kInvalidBody) continue;
        Vec3 lo, hi, dir;
        world.physics.bounds(b.body, lo, hi);
        const Vec3 nearest{std::clamp(center.x, lo.x, hi.x), std::clamp(center.y, lo.y, hi.y), std::clamp(center.z, lo.z, hi.z)};
        const f32 strength = reach(nearest, dir);
        if (strength <= 0.0f) continue;
        sim::damageBreakable(b, t.pushSpeed * strength, nearest);
        if (b.moves) shove(b.body, strength, dir);
    }
    for (auto [id, p] : world.state.pieces) {
        Vec3 dir;
        if (const f32 strength = reach(p.position, dir); strength > 0.0f) shove(p.body, strength, dir);
    }
}

// After the physics step
void stepBreakables(World& world) {
    WorldState& s = world.state;
    if (s.breakables.capacity() == 0) return;
    sim::hitBreakables(world.physics, s.breakables, world.tuning.breaking);
    sim::stepBreakables(world.physics, s.breakables, s.pieces, world.breakShapes, world.tuning.breaking, s.tick, [&](Id<sim::Breakable>, const sim::Breakable& b) {
        world.events.push(makeEvent(EventKind::Break, kNoPlayer, b.position, static_cast<f32>(world.breakShapes[b.shape].pieces.size())));
    });
    for (auto [id, b] : s.breakables) // one that fell out of the arena comes back to its place
        if (b.moves && !b.broken && world.physics.position(b.body).y < world.arenaMin.y) {
            world.physics.setTransform(b.body, world.breakSpots[id.slot].position, world.breakSpots[id.slot].rotation);
            world.physics.setLinearVelocity(b.body, {});
            world.physics.setAngularVelocity(b.body, {});
        }
    sim::senseBreakables(world.physics, s.breakables, s.pieces);
}

// Water carries the pieces and the loose ones (before the physics step)
void floatBreakables(World& world) {
    if (world.waters.empty()) return;
    for (auto [id, b] : world.state.breakables)
        if (b.moves && !b.broken) sim::applyWater(world.physics, world.waters, b.body, world.tickDt);
    for (auto [id, p] : world.state.pieces) sim::applyWater(world.physics, world.waters, p.body, world.tickDt);
}

// A new round: all whole again, in their places
void resetBreakables(World& world) {
    for (auto [id, b] : world.state.breakables) {
        const World::BreakSpot& s = world.breakSpots[id.slot];
        sim::mendBreakable(world.physics, b, world.breakShapes[b.shape], world.tuning.breaking, s.position, s.rotation);
    }
    sim::clearPieces(world.state.pieces);
}

} // namespace sandbox
