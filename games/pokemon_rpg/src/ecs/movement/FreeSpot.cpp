#include "pokemon_rpg/ecs/movement/FreeSpot.h"

#include <cmath>

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/physics/Boxes.h"
#include "pokemon_rpg/ecs/movement/LocomotionRules.h"
#include "pokemon_rpg/world/INavigationQuery.h"

namespace pokemon_rpg
{
using engine::CollisionComponent;
using engine::EntityID;
using engine::PositionComponent;
using engine::Registry;
using engine::Vec2f;
using engine::Volume;
namespace Boxes = engine::Boxes;

namespace
{
    bool isFree(const INavigationQuery &navigation, const CollisionComponent &collider, Vec2f at, EntityID self,
                Traversal traversal, float z)
    {
        const Volume volume = Boxes::volumeOf(collider, at.x, at.y, z);
        return navigation.inBounds(volume.footprint) && navigation.isPassable(volume.footprint, traversal) &&
               !navigation.isBlocked(volume, self);
    }
}

std::optional<Vec2f> FreeSpot::nearest(const INavigationQuery &navigation, const CollisionComponent &collider,
                                       Vec2f position, EntityID self, Traversal traversal, float maxDistance,
                                       float z)
{
    if (isFree(navigation, collider, position, self, traversal, z))
        return position;
    const int rings = static_cast<int>(std::floor(maxDistance));
    for (int r = 1; r <= rings; ++r)
    {
        std::optional<Vec2f> best;
        int bestSquared = 0;
        // The ring of Chebyshev radius r, from the top middle, clockwise.
        auto consider = [&](int dx, int dy)
        {
            const int squared = dx * dx + dy * dy;
            if (best && squared >= bestSquared)
                return;
            const Vec2f at{position.x + static_cast<float>(dx), position.y + static_cast<float>(dy)};
            if (isFree(navigation, collider, at, self, traversal, z))
            {
                best = at;
                bestSquared = squared;
            }
        };
        for (int dx = 0; dx <= r; ++dx)
            consider(dx, -r);
        for (int dy = -r + 1; dy <= r; ++dy)
            consider(r, dy);
        for (int dx = r - 1; dx >= -r; --dx)
            consider(dx, r);
        for (int dy = r - 1; dy >= -r; --dy)
            consider(-r, dy);
        for (int dx = -r + 1; dx < 0; ++dx)
            consider(dx, -r);
        if (best)
            return best;
    }
    return std::nullopt;
}

bool FreeSpot::settle(Registry &registry, EntityID entity, const INavigationQuery &navigation, float maxDistance)
{
    const auto *collider = registry.get<CollisionComponent>(entity);
    auto *position = registry.get<PositionComponent>(entity);
    if (!collider || !position)
        return false;
    const Traversal traversal = LocomotionRules::profileOf(registry, entity).passable;
    const Vec2f from{position->x, position->y};
    const std::optional<Vec2f> to = nearest(navigation, *collider, from, entity, traversal, maxDistance);
    if (!to || (to->x == from.x && to->y == from.y))
        return false;
    position->x = to->x;
    position->y = to->y;
    return true;
}

} // namespace pokemon_rpg
