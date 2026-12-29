// Moving platforms and zones (source module modules/objects), scene objects composed in assets/game.compose. The module says how far along
// its path a platform is; here it becomes a kinematic body that pushes and carries.
#include "sim/Systems.h"

#include "mealkit/core/Log.h"
#include "mealkit/scene/SceneParts.h"

namespace sandbox {

namespace scene = mealkit::scene;

namespace {
constexpr const char* kSystem = "objects.platform";
}

MEALKIT_SCENE_PART(platform, Platform, "objects.platform", objects::Platform) {
    (void)entity;
    constexpr f32 kMillimeters = 1000.0f; // const-ok: unit
    part.mode = object.mode;
    part.speed = object.speed > 0.0f ? static_cast<u32>(object.speed * kMillimeters) : 0u;
    part.wait = object.wait;
    part.stopped = object.stopped;
    return object.tag;
}

MEALKIT_SCENE_PART(zone, Zone, "objects.trigger", objects::Trigger) {
    const scene::Bounds b = scene::areaBounds(entity);
    part.center = (b.min + b.max) * 0.5f;
    part.halfSize = (b.max - b.min) * 0.5f;
    return object.tag;
}

void addSceneKinds(std::vector<const char*>& kinds) { scene::addPartKinds(kinds); }

void createPlatforms(World& world, const scene::Scene& level) {
    scene::placeParts(world.systems, world.state.parts, level);
    world.platforms.clear();
    u32 slot = 0;
    for (const scene::Entity& e : level.entities) {
        if (!e.is<Platform>()) continue;
        if (slot == kMaxPlatforms) {
            MEALKIT_WARN("platform '%s': more than %u platforms, the rest is left out", e.name.c_str(), kMaxPlatforms);
            break;
        }
        const std::string name = scene::readObject<Platform>(e).path;
        World::PlatformBody p;
        p.entity = e.id;
        for (const scene::Entity& other : level.entities)
            if (!name.empty() && other.is(scene::kTypePath) && other.name == name) p.path = scene::readPath(other);
        if (p.path.valid()) {
            if (auto* part = world.state.parts.edit<objects::Platform>("Platform", slot, kSystem)) {
                part->length = p.path.length;
                part->closed = p.path.closed;
            }
        } else {
            MEALKIT_WARN("platform '%s': no path object '%s' - it stands still", e.name.c_str(), name.c_str());
            p.path.points = {e.position};
        }
        mealkit::physics::BodyDesc d;
        d.motion = mealkit::physics::Motion::Kinematic;
        d.position = platformPosition(world.state, p, slot);
        d.friction = world.tuning.solidFriction;
        world.state.platformBodies[slot] = world.physics.createBox(e.scale * 0.5f, d);
        world.platforms.push_back(std::move(p));
        ++slot;
    }
}

Vec3 platformPosition(const WorldState& state, const World::PlatformBody& platform, u32 slot) {
    const auto* part = state.parts.find<objects::Platform>("Platform", slot, kSystem);
    return platform.path.valid() ? scene::pathPoint(platform.path, part ? part->distance : 0u) : platform.path.points.front();
}

// By velocity, not by placing it: that pushes what is in the way, and sim::standsOn gives it to the characters on top
void movePlatforms(World& world) {
    for (u32 slot = 0; slot < world.platforms.size(); ++slot) {
        const World::PlatformBody& p = world.platforms[slot];
        const mealkit::physics::BodyId body = world.state.platformBodies[slot];
        world.physics.setLinearVelocity(body, (platformPosition(world.state, p, slot) - world.physics.position(body)) / world.tickDt);
    }
}

} // namespace sandbox
