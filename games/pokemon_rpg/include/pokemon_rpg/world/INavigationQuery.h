#pragma once

#include "engine/ecs/EntityID.h"
#include "engine/math/AABB.h"
#include "pokemon_rpg/world/Traversal.h"

namespace pokemon_rpg
{
// ---------------------------------------------------------------------------
// INavigationQuery — what movement asks about the world: is a box on the map,
// can it cross the tiles under it, and is it in another entity's way.
// Implemented in session/ (SessionNavigation, D25), so world/ stays free of
// entities and ecs/ never sees Map.
// ---------------------------------------------------------------------------
class INavigationQuery
{
public:
    virtual ~INavigationQuery() = default;

    // The box lies wholly inside the map (touching the far edges counts).
    virtual bool inBounds(const engine::AABB &box) const = 0;
    // Every tile under the box allows one of `traversal`. False when the box is
    // out of bounds, so callers need not check inBounds first.
    virtual bool isPassable(const engine::AABB &box, Traversal traversal) const = 0;
    // The box overlaps a solid entity other than `self`.
    virtual bool isBlocked(const engine::AABB &box, engine::EntityID self) const = 0;
};

} // namespace pokemon_rpg
