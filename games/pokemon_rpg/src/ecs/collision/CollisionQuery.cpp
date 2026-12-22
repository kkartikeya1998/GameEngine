#include "pokemon_rpg/ecs/collision/CollisionQuery.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "pokemon_rpg/ecs/battle/BattleQuery.h"
#include "pokemon_rpg/ecs/graphics/SpriteDepth.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"
#include "pokemon_rpg/ecs/movement/ElevationQuery.h"
#include "pokemon_rpg/world/SpatialIndex.h"

namespace pokemon_rpg
{
using engine::AABB;
using engine::CollisionComponent;
using engine::EntityID;
using engine::PositionComponent;
using engine::Registry;
using engine::SpriteAssetComponent;

namespace
{
    // Whether the two pass through each other (D181): one is in the running battle,
    // the other a Pokemon (it has an ElevationComponent) that isn't.
    bool passEachOther(const Registry& registry, EntityID a, EntityID b)
    {
        const bool aFights = BattleQuery::inBattle(registry, a);
        if (aFights == BattleQuery::inBattle(registry, b))
            return false;
        return registry.has<ElevationComponent>(aFights ? b : a);
    }
}

namespace CollisionQuery {

ZSpan spanOf(const CollisionComponent* collider, float z)
{
    if (!collider)
        return ZSpan{z, kUnbounded};
    const float bottom = z + collider->offsetZ;
    return ZSpan{bottom, bottom + collider->sizeZ};
}

Volume volumeOf(const CollisionComponent& collider, float x, float y, float z)
{
    return Volume{collider.resolve(x, y), spanOf(&collider, z)};
}

Volume volumeOf(const CollisionComponent* collider, float x, float y, float z)
{
    return collider ? volumeOf(*collider, x, y, z) : Volume{AABB{x, y, 0.f, 0.f}, spanOf(nullptr, z)};
}

std::optional<Volume> bodyOf(const Registry& registry, EntityID id)
{
    const auto* position = registry.get<PositionComponent>(id);
    if (!position)
        return std::nullopt;
    return volumeOf(registry.get<CollisionComponent>(id), position->x, position->y, ElevationQuery::zOf(registry, id));
}

bool isAreaBlocked(const Registry& registry, const SpatialIndex& index, const Volume& volume, EntityID self,
                   const Volume* from)
{
    return index.query(volume.footprint, [&](EntityID id) {
        if (id == self)
            return false;
        const auto* collision = registry.get<CollisionComponent>(id);
        const auto* position = registry.get<PositionComponent>(id);
        if (!collision || !position || !collision->solid)
            return false; // destroyed since the rebuild, or a trigger (ground items, warps): never blocks
        const Volume other = volumeOf(*collision, position->x, position->y, ElevationQuery::zOf(registry, id));
        if (!volume.intersects(other) || passEachOther(registry, self, id))
            return false;
        return !(from && registry.has<ElevationComponent>(id) && from->intersects(other));
    });
}

Floor floorUnder(const Registry& registry, const SpatialIndex& index, const Volume& volume, EntityID self)
{
    Floor floor; // the ground: a top must be above it to count
    index.query(volume.footprint, [&](EntityID id) {
        if (id == self)
            return false;
        const auto* collision = registry.get<CollisionComponent>(id);
        const auto* position = registry.get<PositionComponent>(id);
        if (!collision || !position || !collision->solid || registry.has<ElevationComponent>(id))
            return false;
        const Volume box = volumeOf(*collision, position->x, position->y, ElevationQuery::zOf(registry, id));
        const float top = box.span.top;
        // Unbounded boxes have no top to stand on; a top above the feet is in the way, not under them.
        if (top == kUnbounded || top > volume.span.bottom || !volume.footprint.intersects(box.footprint))
            return false;
        if (top > floor.z)
        {
            const auto* sprite = registry.get<SpriteAssetComponent>(id);
            floor = Floor{top, sprite ? spriteDepth(*sprite, *position) : position->y};
        }
        return false;
    });
    return floor;
}

}

} // namespace pokemon_rpg
