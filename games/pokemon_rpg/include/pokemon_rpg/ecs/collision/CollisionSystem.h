#pragma once
#include "engine/ecs/Registry.h"
#include "engine/math/AABB.h"

namespace pokemon_rpg
{
class SpatialIndex;

namespace CollisionSystem {
    // True if box overlaps the collision box of a solid entity other than
    // `self` (so a moving entity doesn't collide with its own not-yet-updated
    // box). Candidates come from the spatial index; the overlap is checked
    // against their current Position and Collision (S29, D39).
    bool isAreaBlocked(const engine::Registry& registry, const SpatialIndex& index, const engine::AABB& box,
                       engine::EntityID self = engine::NullEntity);
}

} // namespace pokemon_rpg
