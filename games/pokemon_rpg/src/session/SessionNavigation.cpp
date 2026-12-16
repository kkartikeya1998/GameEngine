#include "pokemon_rpg/session/SessionNavigation.h"

#include "pokemon_rpg/ecs/collision/CollisionSystem.h"
#include "pokemon_rpg/world/Map.h"

namespace pokemon_rpg
{
using engine::AABB;
using engine::EntityID;

bool SessionNavigation::inBounds(const AABB &box) const
{
    return map_.inBounds(box);
}

bool SessionNavigation::isPassable(const AABB &box, Traversal traversal) const
{
    // Bounds first: Map::isPassable reads tiles with tile_at, which asserts.
    return map_.inBounds(box) && map_.isPassable(box, traversal);
}

bool SessionNavigation::isBlocked(const AABB &box, EntityID self) const
{
    return CollisionSystem::isAreaBlocked(registry_, index_, box, self);
}

} // namespace pokemon_rpg
