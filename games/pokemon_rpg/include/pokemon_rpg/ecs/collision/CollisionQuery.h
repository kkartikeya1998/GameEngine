#pragma once
#include <optional>

#include "engine/ecs/Registry.h"
#include "engine/math/AABB.h"
#include "pokemon_rpg/world/Floor.h"
#include "pokemon_rpg/world/Volume.h"

namespace engine { struct CollisionComponent; }

namespace pokemon_rpg
{
class SpatialIndex;

namespace CollisionQuery {
    // The volume of `collider` for an entity at (x, y) whose feet are at
    // elevation z (world px above the map's ground): the footprint resolved
    // as today, the span from z + offsetZ up by sizeZ (unbounded without a
    // height). The only place a collider becomes a Volume.
    Volume volumeOf(const engine::CollisionComponent& collider, float x, float y, float z = 0.f);

    // The volume of an entity's box at (x, y, z): its collider, or a point
    // footprint of unbounded height without one.
    Volume volumeOf(const engine::CollisionComponent* collider, float x, float y, float z = 0.f);

    // The volume of `id` where it is now: volumeOf its collider, or of none, at its
    // position and its z (ElevationQuery::zOf). None without a position.
    std::optional<Volume> bodyOf(const engine::Registry& registry, engine::EntityID id);

    // The span of volumeOf alone, for a footprint the caller has already.
    ZSpan spanOf(const engine::CollisionComponent* collider, float z = 0.f);

    // True if volume overlaps the volume of a solid entity other than `self`
    // (so a moving entity doesn't collide with its own not-yet-updated box).
    // Candidates come from the spatial index by footprint; the overlap is
    // checked against their current Position, Collision and elevation (z of
    // their ElevationComponent, else 0) (S29, D39). With `from`, where `self`
    // comes from, a mover (an entity with an ElevationComponent) that overlaps
    // that already doesn't block. While a battle runs, who is in it and a mover that
    // isn't never block each other, whichever of the two is `self` (D181); who
    // has no elevation (a prop, an NPC like the fox) blocks everyone.
    bool isAreaBlocked(const engine::Registry& registry, const SpatialIndex& index, const Volume& volume,
                       engine::EntityID self = engine::NullEntity, const Volume* from = nullptr);

    // The floor under `volume` (INavigationQuery::floorUnder): of the solid
    // entities other than `self` that aren't movers (no ElevationComponent: nobody
    // stands on a Pokemon) and whose footprint overlaps the volume's, the
    // highest finite top that is at or below volume.span.bottom and above the
    // ground (z 0). Its depth is that entity's spriteDepth, or its position's y
    // without a sprite. A default Floor (the ground) if there is none.
    Floor floorUnder(const engine::Registry& registry, const SpatialIndex& index, const Volume& volume,
                     engine::EntityID self = engine::NullEntity);
}

} // namespace pokemon_rpg
