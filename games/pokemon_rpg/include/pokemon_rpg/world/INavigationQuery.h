#pragma once

#include "engine/ecs/EntityID.h"
#include "engine/math/AABB.h"
#include "engine/physics/Volume.h"
#include "pokemon_rpg/world/Floor.h"
#include "pokemon_rpg/world/Traversal.h"

namespace pokemon_rpg
{
// ---------------------------------------------------------------------------
// INavigationQuery — what movement asks about the world: is a box on the map,
// can it cross the tiles under it, is it in another entity's way, and what
// would it stand on. The map questions take the footprint; the entity questions
// take the whole volume, so a box is only in the way at the heights it spans
// (docs/10_height).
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
    // The volume overlaps the volume of a solid entity other than `self`, or
    // `self` may not be there (the edge of a battle's field).
    virtual bool isBlocked(const engine::Volume &volume, engine::EntityID self) const = 0;
    // isBlocked(to, self) for a step of `self` from `from`, except that a mover
    // it overlaps already (it came down on one) isn't in its way: both walk out.
    virtual bool isStepBlocked(const engine::Volume &from, const engine::Volume &to, engine::EntityID self) const
    {
        (void)from; // an implementation without movers
        return isBlocked(to, self);
    }
    // The floor under the volume: the highest finite top above the ground, at
    // or below the volume's bottom (its feet), of a solid entity other than
    // `self` that isn't a mover (nobody stands on a Pokemon) and whose footprint overlaps it; the map's ground (a default Floor)
    // if there is none.
    virtual Floor floorUnder(const engine::Volume &volume, engine::EntityID self) const = 0;
};

} // namespace pokemon_rpg
