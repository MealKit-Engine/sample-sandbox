#pragma once

#include "mealkit/core/Reflect.h"
#include "objects/sim/Objects.h" // source module modules/objects
#include "sim/Tables.h"

// Scene object kinds declared by the game. Shown in the editor [Add] menu and inspector, and field values are saved in the scene file.
// The World reads them with scene::readObject<T>(entity) when a match starts (sim/World.cpp loadScene).
// Values that differ per map (ranges, counts, heights) go into the position/size/fields of these objects instead of code constants (docs/CODING_MODEL.md "Where to put numbers").
namespace sandbox {

// A pad that launches you upward when stepped on. The top face of the box placed in the scene is where you step (rotation ignored).
MEALKIT_OBJECT(JumpPad) {
    static constexpr const char* kObjectLabel = "Jump pad";
    MEALKIT_FIELD(mealkit::f32, power, 14.0f, "Jump power (m/s)");
    MEALKIT_FIELD(mealkit::Ticks, cooldown, mealkit::Ticks::seconds(0.6667f), "Cooldown (s)");
};

// Match area (one per scene). The box's size is the rule itself (rotation ignored):
//   width/depth = range the AI roams, range where fallen boxes are dropped again
//   bottom = falling below this is death / top = height from which fallen boxes are dropped again
MEALKIT_OBJECT(MatchArea) {
    static constexpr const char* kObjectLabel = "Match area";
    static constexpr mealkit::u32 kObjectFlags = mealkit::reflect::kObjectArea;
};

// When a match starts, boxes are scattered inside this area (in scene order if there are several). The kind is a row of the box kind table (tables/props.table)
MEALKIT_OBJECT(PropSpawnArea) {
    static constexpr const char* kObjectLabel = "Crate area";
    static constexpr mealkit::u32 kObjectFlags = mealkit::reflect::kObjectArea;
    MEALKIT_FIELD(mealkit::u32, count, 2000, "Number of crates");
    MEALKIT_FIELD(mealkit::RowRef<PropKind>, kind, "crate", "Kind of crate");
};

// A car stands here when a match starts, facing the object's +z, and comes back here when it falls out of the arena
MEALKIT_OBJECT(CarSpawn) {
    static constexpr const char* kObjectLabel = "Car spot";
    static constexpr mealkit::u32 kObjectFlags = mealkit::reflect::kObjectMarker;
};

// A box that travels along a scene `path` object and carries whoever stands on it. The path gives the box's middle; the size is the box's own
// (rotation ignored). Composed as `kind Platform` in assets/game.compose
MEALKIT_OBJECT(Platform) {
    static constexpr const char* kObjectLabel = "Moving platform";
    MEALKIT_FIELD(std::string, path, "", "Path to follow (name of a path object)");
    MEALKIT_FIELD(objects::PathMode, mode, objects::PathMode::PingPong, "How it moves (Loop: round and round, PingPong: there and back, Once: one way per call)");
    MEALKIT_FIELD(mealkit::f32, speed, 3.0f, "Speed (m/s)");
    MEALKIT_FIELD(mealkit::Ticks, wait, mealkit::Ticks::seconds(2.0f), "Wait at the ends (s)");
    MEALKIT_FIELD(bool, stopped, false, "Stands still until called (objects.platform.go)");
    MEALKIT_FIELD(std::string, tag, "", "Tag (`from` and `to` in flow.table)|pick=list:flow.from");
};

// Breaks into the pieces of its model (Blender add-on, Cut into Pieces) when it has been hit enough: impacts of 4 m/s and more, and pushes, add up
// (tuning "breaking"). Whole again in the next round
MEALKIT_OBJECT(Breakable) {
    static constexpr const char* kObjectLabel = "Breakable object";
    MEALKIT_FIELD(mealkit::f32, toughness, 1.0f, "Toughness (times breaking.strength in the tuning)|range=0.1..10");
    MEALKIT_FIELD(bool, moves, false, "Can be pushed before it breaks (off: fixed)");
};

// An area whose enter and exit events drive rows of tables/flow.table. Composed as `kind Zone`
MEALKIT_OBJECT(Zone) {
    static constexpr const char* kObjectLabel = "Zone";
    static constexpr mealkit::u32 kObjectFlags = mealkit::reflect::kObjectArea;
    MEALKIT_FIELD(std::string, tag, "", "Tag (`from` in flow.table)|pick=list:flow.from");
};

} // namespace sandbox
