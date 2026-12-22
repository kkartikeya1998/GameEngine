#include "pokemon_rpg/ecs/battle/MovePath.h"

#include <algorithm>
#include <cmath>

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/math/AABB.h"
#include "engine/physics/Boxes.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"
#include "pokemon_rpg/ecs/battle/MoveMotionSystem.h"
#include "pokemon_rpg/ecs/collision/BodyRules.h"
#include "pokemon_rpg/world/INavigationQuery.h"
#include "pokemon_rpg/world/SpatialIndex.h"

namespace pokemon_rpg
{
using engine::AABB;
using engine::CollisionComponent;
using engine::EntityID;
using engine::PositionComponent;
using engine::Registry;
using engine::Vec2f;
using engine::Volume;
using engine::ZSpan;
namespace Boxes = engine::Boxes;

namespace MovePath
{
namespace
{
    constexpr float kStep = 8.f; // world px between two looks at the walls: far less than a tile

    Vec2f along(Vec2f from, Vec2f delta, float t) { return {from.x + delta.x * t, from.y + delta.y * t}; }

    // Whether the tile under a point lets it through; not off the map.
    bool isOpen(const INavigationQuery &navigation, Vec2f point)
    {
        // 1 px wide: a box without a width on a tile's edge would lie on no tile.
        return navigation.isPassable(AABB{point.x - 0.5f, point.y - 0.5f, 1.f, 1.f},
                                     Traversal::Walking | Traversal::Surfing | Traversal::Flying);
    }
}

std::optional<float> firstObstacle(const Registry &registry, const INavigationQuery &navigation,
                                   const SpatialIndex &spatial, const ZSpan &span, Vec2f from, Vec2f delta)
{
    std::optional<float> best;
    const AABB point{from.x, from.y, 0.f, 0.f};
    const AABB way{std::min(from.x, from.x + delta.x), std::min(from.y, from.y + delta.y), std::abs(delta.x),
                   std::abs(delta.y)};
    spatial.query(way, [&](EntityID id)
    {
        const auto *collision = registry.get<CollisionComponent>(id);
        const auto *pos = registry.get<PositionComponent>(id);
        if (!collision || !pos || !collision->solid || BodyRules::isMover(registry, id) ||
            registry.has<CombatantComponent>(id))
            return false;
        const Volume prop = Boxes::volumeOf(*collision, pos->x, pos->y);
        if (!prop.span.overlaps(span))
            return false;
        const float t = MoveMotionSystem::sweepEntry(point, delta, prop.footprint);
        if (t >= 0.f && (!best || t < *best))
            best = t;
        return false;
    });

    if (!isOpen(navigation, along(from, delta, 1.f)))
    {
        float open = 0.f;
        float closed = 1.f;
        for (int i = 0; i < 6; ++i) // a 64th of the way: less than a pixel of a short one
        {
            const float middle = (open + closed) / 2.f;
            (isOpen(navigation, along(from, delta, middle)) ? open : closed) = middle;
        }
        best = std::min(best.value_or(1.f), open);
    }
    return best;
}

Vec2f reach(const Registry &registry, const INavigationQuery &navigation, const SpatialIndex &spatial,
            const ZSpan &span, Vec2f from, Vec2f to)
{
    const Vec2f way{to.x - from.x, to.y - from.y};
    const int steps = std::max(1, static_cast<int>(std::ceil(std::sqrt(way.x * way.x + way.y * way.y) / kStep)));
    const Vec2f delta{way.x / static_cast<float>(steps), way.y / static_cast<float>(steps)};
    for (int i = 0; i < steps; ++i)
    {
        const Vec2f at = along(from, delta, static_cast<float>(i));
        if (const std::optional<float> t = firstObstacle(registry, navigation, spatial, span, at, delta))
            return along(at, delta, *t);
    }
    return to;
}

bool isClear(const Registry &registry, const INavigationQuery &navigation, const SpatialIndex &spatial,
             const ZSpan &span, Vec2f from, Vec2f to)
{
    return reach(registry, navigation, spatial, span, from, to) == to;
}
} // namespace MovePath

} // namespace pokemon_rpg
