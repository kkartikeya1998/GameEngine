#include "game/session/SessionNavigation.h"

#include "game/ecs/collision/CollisionSystem.h"
#include "game/world/Map.h"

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
