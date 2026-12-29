#pragma once

#include "mealkit/core/Composition.h"
#include "mealkit/core/Reflect.h"
#include "mealkit/sim/Movement.h"
#include "mealkit/sim/Table.h"
#include "quest/sim/Quest.h" // source module modules/quest

// Definition data tables (docs/CODING_MODEL.md "Many items of the same shape"): game data with many rows of the same shape.
// Values are in assets/tables/*.table (editor [Tables] panel, CSV import/export). When a match starts, app/Headless.cpp reads them and copies them into the World.
// Other data (scene objects etc.) points to rows with RowRef<row type> (name id).
namespace sandbox {

// Box kinds: chosen by box spawn areas (PropSpawnArea.kind)
MEALKIT_STRUCT(PropKind) {
    MEALKIT_FIELD(mealkit::f32, sizeMin, 0.28f, "Smallest half size (m)");
    MEALKIT_FIELD(mealkit::f32, sizeMax, 0.64f, "Largest half size (m)");
    MEALKIT_FIELD(mealkit::f32, stretchMin, 0.8f, "Least stretch per axis (times)");
    MEALKIT_FIELD(mealkit::f32, stretchMax, 1.2f, "Most stretch per axis (times)");
    MEALKIT_FIELD(mealkit::f32, density, 200.0f, "Density (kg/m³)|range=1..2000");
    MEALKIT_FIELD(mealkit::f32, minMass, 5.0f, "Smallest mass (kg)");
    MEALKIT_FIELD(mealkit::f32, friction, 0.6f, "Friction|range=0..2");
    MEALKIT_FIELD(mealkit::f32, restitution, 0.15f, "Bounciness|range=0..1");
};
MEALKIT_TABLE(PropKind, "tables/props.table", 0); // simulation table: goes into the content hash

// Character body kinds: chosen per player via match start data (loadout). AI and players who didn't choose get the first row
MEALKIT_STRUCT(BodyKind) {
    MEALKIT_FIELD(mealkit::f32, speedScale, 1.0f, "Move speed (times)");
    MEALKIT_FIELD(mealkit::f32, massScale, 1.0f, "Mass (times)");
    MEALKIT_FIELD(mealkit::sim::MoveMode, movement, mealkit::sim::MoveMode::Capsule, "Movement mode");
};
MEALKIT_TABLE(BodyKind, "tables/bodies.table", 0);

// Flow rows: one event of a composed system -> one action (engine docs/MODULES.md "Flow rows"). None yet: kits and designers add them
using mealkit::systems::FlowRow;
MEALKIT_TABLE(FlowRow, "tables/flow.table", 0);

// Quests: every player has their own (PlayerSlot.quests). Which row and objective a deed counts for is in sim/Quests.cpp
using quest::QuestRow;
MEALKIT_TABLE(QuestRow, "tables/quests.table", 0);

} // namespace sandbox
