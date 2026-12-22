#pragma once
#include "engine/ecs/EntityID.h"
#include "engine/physics/Volume.h"
#include "pokemon_rpg/world/Traversal.h"

namespace pokemon_rpg
{
class INavigationQuery;

// ---------------------------------------------------------------------------
// StepRules — whether a place is free for an entity (docs/22_mover, D239): the
// one question of the walk, the dash and FreeSpot. It joins what INavigationQuery
// says about the map with what it says about the others, in this order: bounds,
// tiles, bodies. No tile is asked for off the map.
// ---------------------------------------------------------------------------
namespace StepRules
{
    // Whether `self` may go from `from` to `to`: on the map, on tiles `modes`
    // cross, in nobody's way. A mover it overlaps at `from` already lets it out
    // (INavigationQuery::isStepBlocked). Only `to` is looked at, not the way there.
    bool isFree(const INavigationQuery &navigation, const engine::Volume &from, const engine::Volume &to,
                engine::EntityID self, Traversal modes);

    // Whether `self` may be put at `at`: as above, but every overlap counts.
    bool isFree(const INavigationQuery &navigation, const engine::Volume &at, engine::EntityID self, Traversal modes);
}

} // namespace pokemon_rpg
