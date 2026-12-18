#include "pokemon_rpg/session/SessionNavigation.h"

#include "pokemon_rpg/ecs/collision/CollisionQuery.h"
#include "pokemon_rpg/session/BattleBounds.h"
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

bool SessionNavigation::isBlocked(const Volume &volume, EntityID self) const
{
    if (bounds_ && bounds_->blocks(volume.footprint, self))
        return true;
    return CollisionQuery::isAreaBlocked(registry_, index_, volume, self);
}

bool SessionNavigation::isStepBlocked(const Volume &from, const Volume &to, EntityID self) const
{
    if (bounds_ && bounds_->blocks(to.footprint, self))
        return true;
    return CollisionQuery::isAreaBlocked(registry_, index_, to, self, &from);
}

Floor SessionNavigation::floorUnder(const Volume &volume, EntityID self) const
{
    return CollisionQuery::floorUnder(registry_, index_, volume, self);
}

} // namespace pokemon_rpg
