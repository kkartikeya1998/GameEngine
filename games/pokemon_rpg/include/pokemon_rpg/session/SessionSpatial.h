#pragma once

#include <optional>

#include "engine/ecs/EntityID.h"
#include "engine/math/AABB.h"

namespace engine { class Registry; }
namespace engine { class SpatialIndex; }

namespace pokemon_rpg
{
class Map;

// ---------------------------------------------------------------------------
// SessionSpatial — fills the session's SpatialIndex from the registry (S29,
// D39). The index holds every entity with a Position and a Collision box, plus
// world items without a Collision box (at a one-tile box, as pickups test
// them). rebuild runs first in each fixed step; reindex runs right after
// anything moves an indexed entity, so queries later in the same step see
// where it is now. Today only MovementSystem moves entities that have a box.
// ---------------------------------------------------------------------------
namespace SessionSpatial
{
    // The box id is indexed at, or nullopt if it has none (see above).
    std::optional<engine::AABB> boxOf(const engine::Registry &registry, engine::EntityID id, float tileSize);

    // Sizes the grid to the map (one cell per tile) and indexes every entity with a box.
    void rebuild(engine::SpatialIndex &index, const engine::Registry &registry, const Map &map);

    // Re-indexes id at its current box, or drops it if it no longer has one.
    void reindex(engine::SpatialIndex &index, const engine::Registry &registry, engine::EntityID id, float tileSize);
}

} // namespace pokemon_rpg
