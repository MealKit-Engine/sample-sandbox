#include "view/Draw.h"

#include "vehicle/view/VehicleView.h" // source module modules/vehicle

#include "mealkit/render/SceneLights.h"

#include <algorithm>
#include <cmath>

using namespace mealkit;

namespace sandbox {

void applyEnvironment(const scene::Environment& env, asset::ModelCache& models, render::FrameParams& frame) {
    frame.sunDirection = env.sunDirection;
    frame.sunColor = env.sunColor;
    frame.skyColor = env.skyColor;
    frame.groundColor = env.groundColor;
    frame.fogColor = env.fogColor;
    frame.fogDensity = env.fogDensity;
    frame.environment = models.environment(env.hdri);
    frame.environmentIntensity = env.hdriIntensity;
    frame.environmentRotation = env.hdriRotation * (3.14159265f / 180.0f);
    frame.post = render::postParams(models, env.post);
}

void applyLights(const scene::Scene& scene, const WorldView& view, f64 viewTime, std::vector<render::PointLight>& lights,
                 render::FrameParams& frame) {
    lights.clear();
    render::addSceneLights(scene, lights);
    for (const WorldView::Flash& f : view.flashes) { // brief light at the moment of a push (view-side effect, off after 0.25 s)
        const f32 t = static_cast<f32>(viewTime - f.time) / 0.25f;
        if (t >= 0.0f && t < 1.0f) lights.push_back({f.position, 4.0f, Vec3{1.0f, 0.75f, 0.4f} * (6.0f * (1.0f - t))});
    }
    frame.lights = lights.data();
    frame.lightCount = static_cast<u32>(lights.size());
}

void applyProbes(const scene::Scene& scene, asset::ModelCache& models, std::vector<render::ReflectionProbe>& probes,
                 render::FrameParams& frame) {
    render::probes(models, scene, probes);
    frame.probes = probes.data();
    frame.probeCount = static_cast<u32>(probes.size());
}

void drawScene(const scene::Scene& scene, asset::ModelCache& models, const Vec3& eye, f64 viewTime, render::DrawList& out,
               const World* world) {
    render::addSceneOccluders(scene, out); // boxes that hide what is behind them
    const render::MeshId box = models.boxMesh();
    for (const scene::Entity& e : scene.entities) {
        if (!scene::visibleInGame(e, &reflect::moduleObjectTypes())) continue; // spawn points/areas are invisible in the game
        if (world && (e.is<Platform>() || e.is<Breakable>())) continue; // drawPlatforms, drawBreakables
        Vec3 position = e.position;
        Quat rotation = e.rotation;
        if (world) // a solid a joint made dynamic is drawn where the physics has it (the current tick, not interpolated)
            for (const World::LinkedSolid& l : world->linkedSolids)
                if (l.entity == e.id) {
                    position = world->physics.position(l.body);
                    rotation = world->physics.rotation(l.body);
                }
        if (e.is(scene::kTypeScatter)) { // view-only instances painted in the editor
            render::addScatter(out, models, e, eye);
            continue;
        }
        if (e.is(scene::kTypeTerrain)) {
            if (asset::Terrain* terrain = models.terrain(scene::terrainFile(e)))
                render::addTerrain(out, models, *terrain, e.position, e.scale, e.color, e.flags, eye);
            continue;
        }
        const asset::Model* model = e.model.empty() ? nullptr : models.view(e.model);
        const render::MeshId mesh = model ? models.pickLod(*model, eye, position, e.scale) : box;
        if (model) render::addModel(out, *model, mesh, {position, e.color, rotation, e.scale, e.flags}, scene::animField(e), viewTime);
        else out.add(mesh, {position, e.color, rotation, e.scale, e.flags});
    }
}

void onWorldEvent(const GameEvent& e, const WorldState& state, f64 viewTime, WorldView& view) {
    if (e.kind != EventKind::Push) return;
    std::erase_if(view.flashes, [&](const WorldView::Flash& f) { return viewTime - f.time > 0.25; });
    view.flashes.push_back({e.position + Vec3{0.0f, 1.0f, 0.0f}, viewTime});
    view.hitTime.resize(state.pawns.capacity(), -1.0);
    for (auto [id, pawn] : state.pawns) {
        const Vec3 d = pawn.position - e.position;
        const f32 dist2 = d.x * d.x + d.y * d.y + d.z * d.z;
        if (dist2 > 1e-4f && dist2 <= e.value * e.value) view.hitTime[id.slot] = viewTime; // excluding the pushing Pawn (distance 0)
        else if (dist2 <= 1e-4f && id.slot < view.anims.size()) view.anims[id.slot].params.trigger("push"); // the pusher's animation
    }
}

// One skinned character: the state table's current pose (with its crossfade) into a palette
// and last frame's palette (kept in lastPalette) for the velocity pass of TAA and motion blur
void drawFigure(const asset::Model& figure, const asset::AnimStates& states, const asset::AnimInstance& anim,
                const render::InstanceData& instance, render::DrawList& out, std::vector<asset::BoneMatrix>& lastPalette) {
    thread_local std::vector<asset::JointPose> pose;
    thread_local std::vector<asset::BoneMatrix> palette;
    asset::animPose(states, figure.skeleton, figure.clips, anim, pose);
    asset::skinPalette(figure.skeleton, pose, palette);
    const bool hasLast = lastPalette.size() == palette.size();
    out.addSkinned(figure.lods[0], instance, palette.data(), static_cast<u32>(palette.size()), hasLast ? lastPalette.data() : nullptr);
    lastPalette = palette;
}

// The instance with last frame's pose of the same prop or Pawn (when it moved), then remembers this frame's pose
static void trackMotion(render::InstanceData& instance, std::vector<WorldView::DrawnPose>& poses, u32 slot, u32 generation) {
    if (slot >= poses.size()) poses.resize(slot + 1);
    WorldView::DrawnPose& last = poses[slot];
    const Vec3 p = instance.position;
    const Quat q = instance.rotation;
    const bool moved = last.position.x != p.x || last.position.y != p.y || last.position.z != p.z || last.rotation.x != q.x || last.rotation.y != q.y ||
                       last.rotation.z != q.z || last.rotation.w != q.w;
    if (last.generation == generation && moved)
        render::setPreviousTransform(instance, last.position, last.rotation);
    last = {instance.position, instance.rotation, generation};
}

void drawPlatforms(const scene::Scene& scene, const World& world, const WorldState& previous, const WorldState& current, f32 alpha,
                   asset::ModelCache& models, WorldView& view, render::DrawList& out) {
    for (u32 slot = 0; slot < world.platforms.size(); ++slot) {
        const World::PlatformBody& p = world.platforms[slot];
        for (const scene::Entity& e : scene.entities) {
            if (e.id != p.entity) continue;
            render::InstanceData instance{lerp(platformPosition(previous, p, slot), platformPosition(current, p, slot), alpha), e.color, {}, e.scale, e.flags};
            trackMotion(instance, view.platformPoses, slot, 1);
            out.add(models.boxMesh(), instance);
        }
    }
}

void drawBreakables(const World& world, const WorldState& previous, const WorldState& current, f32 alpha, asset::ModelCache& models, WorldView& view,
                    render::DrawList& out) {
    for (auto [id, b] : current.breakables) {
        if (b.broken) continue;
        const World::BreakSpot& spot = world.breakSpots[id.slot];
        const asset::Model* model = models.view(spot.model);
        if (!model) continue;
        const sim::Breakable* before = previous.breakables.get(id);
        const sim::Breakable& a = before && !before->broken ? *before : b;
        render::InstanceData instance{lerp(a.position, b.position, alpha), spot.color, nlerp(a.rotation, b.rotation, alpha), b.scale, 0};
        trackMotion(instance, view.breakablePoses, id.slot, id.generation);
        out.add(model->lods[0], instance);
    }
    const u32 shrink = Ticks::seconds(0.5f).value; // const-ok: how long a piece takes to vanish
    for (auto [id, b] : current.pieces) {
        const World::BreakSpot& spot = world.breakSpots[b.thing];
        const asset::Model* model = models.view(spot.model);
        if (!model || b.piece >= model->pieces.size()) continue;
        const sim::BreakPiece* before = previous.pieces.get(id);
        const sim::BreakPiece& a = before ? *before : b;
        render::InstanceData instance{lerp(a.position, b.position, alpha), spot.color, nlerp(a.rotation, b.rotation, alpha),
                                      spot.scale * sim::pieceScale(b, current.tick, alpha, shrink), 0};
        trackMotion(instance, view.piecePoses, id.slot, id.generation);
        out.add(model->pieces[b.piece].mesh, instance);
    }
}

// The buggies: body and wheels at the interpolated pose, in the driver's color. Boxes when the models are missing
static void drawCars(const WorldState& previous, const WorldState& current, f32 alpha, const ViewTuning& look, const vehicle::Tuning& tuning,
                     asset::ModelCache& models, WorldView& view, render::DrawList& out) {
    const asset::Model* bodyModel = look.car.body.empty() ? nullptr : models.view(look.car.body);
    const asset::Model* wheelModel = look.car.wheel.empty() ? nullptr : models.view(look.car.wheel);
    const auto add = [&](const asset::Model* model, render::InstanceData instance, std::vector<WorldView::DrawnPose>& poses, u32 slot, u32 generation) {
        trackMotion(instance, poses, slot, generation);
        if (model) render::addModel(out, *model, model->lods[0], instance);
        else out.add(models.boxMesh(), instance);
    };
    for (auto [id, b] : current.cars) {
        const Car* before = previous.cars.get(id);
        const Car& a = before ? *before : b;
        const Vec3 position = lerp(a.position, b.position, alpha);
        const Quat rotation = nlerp(a.rotation, b.rotation, alpha);
        const Pawn* driver = current.pawns.get(b.driver);
        const u8 player = driver ? pawnPlayer(current, *driver) : kNoPlayer;
        const Color color = player != kNoPlayer ? look.playerColors[player % session::kMaxPlayers] : look.car.color;
        add(bodyModel, {position, color.value, rotation, bodyModel ? Vec3{1, 1, 1} : tuning.halfSize * 2.0f, 0}, view.carPoses, id.slot, id.generation);
        for (u32 w = 0; w < vehicle::kWheels; ++w) {
            const vehicle::WheelPose p = vehicle::wheelPose(b.drive, tuning, w, position, rotation);
            const f32 across = tuning.wheelRadius * 2.0f;
            add(wheelModel, {p.position, 0xFFFFFFFFu, p.rotation, wheelModel ? Vec3{1, 1, 1} : Vec3{0.28f, across, across}, 0}, view.wheelPoses,
                id.slot * vehicle::kWheels + w, id.generation);
        }
    }
}

void drawWorld(const WorldState& previous, const WorldState& current, f32 alpha, u8 localPlayer, f64 now, f64 viewTime,
               const ViewTuning& look, const vehicle::Tuning& carTuning, asset::ModelCache& models, WorldView& view, render::DrawList& out,
               const Vec3& localOffset) {
    const PawnLook& pl = look.pawn;
    const render::MeshId box = models.boxMesh();
    const asset::Model* figure = pl.model.empty() ? nullptr : models.view(pl.model);
    if (figure && !figure->skinned()) figure = nullptr;
    view.anims.resize(current.pawns.capacity());
    // Animation advances by view time (stops during hitstop like the rest of the view)
    const f32 dt = view.animTime < 0.0 ? 0.0f : static_cast<f32>(std::max(0.0, viewTime - view.animTime));
    view.animTime = viewTime;
    const i32 set = figure ? view.animStates.findSet(pl.animSet) : -1;
    thread_local std::vector<std::string> events;
    events.clear();
    view.hitTime.resize(current.pawns.capacity(), -1.0);
    for (auto [id, b] : current.props) {
        const Prop* before = previous.props.get(id); // boxes created this tick have no previous state
        const Prop& a = before ? *before : b;
        render::InstanceData instance{lerp(a.position, b.position, alpha), look.propColors[b.colorIndex % kPropColorCount].value,
                                      nlerp(a.rotation, b.rotation, alpha), b.halfExtents * 2.0f, 0};
        trackMotion(instance, view.propPoses, id.slot, id.generation);
        out.add(box, instance);
    }
    drawCars(previous, current, alpha, look, carTuning, models, view, out);
    view.facing.resize(current.pawns.capacity(), 0.0f);
    for (auto [id, b] : current.pawns) {
        const Pawn* before = previous.pawns.get(id); // Pawns created this tick have no previous state
        const Pawn& a = before ? *before : b;
        const u8 player = pawnPlayer(current, b);
        const Vec3 pos = lerp(a.position, b.position, alpha) + (player == localPlayer ? localOffset : Vec3{});
        f32& yaw = view.facing[id.slot];
        if (!before) yaw = 0.0f;
        if (b.velocity.x * b.velocity.x + b.velocity.z * b.velocity.z > pl.turnMinSpeed * pl.turnMinSpeed)
            yaw = std::atan2(b.velocity.x, b.velocity.z);
        const Car* car = current.cars.get(b.car); // a driver leans with the car
        const Car* carBefore = car ? previous.cars.get(b.car) : nullptr;
        if (car) {
            const Vec3 ahead = vehicle::forward(car->rotation);
            yaw = std::atan2(ahead.x, ahead.z); // stays this way when it gets out
        }
        const Quat facing = car ? nlerp(carBefore ? carBefore->rotation : car->rotation, car->rotation, alpha) : quatFromAxisAngle({0, 1, 0}, yaw);
        const Color color = player != kNoPlayer ? look.playerColors[player % session::kMaxPlayers] : pl.aiColor;
        // Pushed flash: an instance value (style preset), so blended toward white regardless of material
        if (!before) view.hitTime[id.slot] = -1.0;
        const f64 sinceHit = viewTime - view.hitTime[id.slot];
        const f32 flash = view.hitTime[id.slot] >= 0.0 && sinceHit < pl.hitFlashSeconds
                              ? pl.hitFlash * (1.0f - static_cast<f32>(sinceHit) / pl.hitFlashSeconds)
                              : 0.0f;
        const u32 flags = render::instanceFlash(0, flash);
        if (b.mover.mode == sim::MoveMode::Ragdoll) { // active ragdoll: each part as a box from its own body
            const sim::Ragdoll& ra = a.mover.mode == sim::MoveMode::Ragdoll ? a.mover.ragdoll : b.mover.ragdoll;
            const sim::Ragdoll& rb = b.mover.ragdoll;
            const Vec3 offset = player == localPlayer ? localOffset : Vec3{};
            for (u32 i = 0; i < sim::kRagdollParts; ++i)
                out.add(box, {lerp(ra.partPositions[i], rb.partPositions[i], alpha) + offset, color.value,
                              nlerp(ra.partRotations[i], rb.partRotations[i], alpha), sim::ragdollPartSize(i, rb.height), flags});
        } else if (figure) { // skinned character: the state table picks clips from movement parameters (assets/animation/<set>.anim)
            WorldView::Anim& anim = view.anims[id.slot];
            if (!before) anim.instance = {};
            anim.params.set("speed", car ? 0.0f : std::sqrt(b.velocity.x * b.velocity.x + b.velocity.z * b.velocity.z));
            anim.params.set("grounded", car || b.mover.grounded != 0);
            const size_t firstEvent = events.size();
            asset::updateAnim(view.animStates, set, figure->clips, anim.instance, anim.params, dt, &events);
            for (size_t i = firstEvent; i < events.size(); ++i) view.animEvents.push_back({std::move(events[i]), pos});
            if (view.figurePalettes.size() <= id.slot) view.figurePalettes.resize(id.slot + 1);
            if (!before) view.figurePalettes[id.slot].clear(); // a new Pawn has no last palette
            render::InstanceData body{pos - rotate(car ? facing : Quat{}, Vec3{0, pl.footOffset, 0}), color.value, facing, {1, 1, 1}, flags};
            trackMotion(body, view.pawnPoses, id.slot, id.generation);
            drawFigure(*figure, view.animStates, anim.instance, body, out, view.figurePalettes[id.slot]);
        } else {
            render::InstanceData body{pos, color.value, facing, pl.bodySize, flags};
            trackMotion(body, view.pawnPoses, id.slot, id.generation);
            render::InstanceData visor{pos + rotate(facing, pl.visorOffset), pl.visorColor.value, facing, pl.visorSize, flags};
            if (body.flags & render::kInstancePrev) { // the visor moved with the body
                const Vec3 before = body.prevPosition - body.position;
                render::setPreviousTransform(visor, visor.position + before, facing);
            }
            out.add(box, body);
            out.add(box, visor);
        }
        if (player == localPlayer) { // my character indicator
            const Quat spin = quatFromAxisAngle({0, 1, 0}, static_cast<f32>(now) * pl.markerSpin);
            const f32 size = pl.markerSize;
            out.add(box, {pos + Vec3{0, pl.markerHeight, 0}, pl.markerColor.value, spin, {size, size, size}, 0});
        }
    }
}

} // namespace sandbox
