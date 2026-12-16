#include "pokemon_rpg/ecs/collision/CollisionQuery.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "pokemon_rpg/world/SpatialIndex.h"

namespace pokemon_rpg
{
using engine::AABB;
using engine::CollisionComponent;
using engine::EntityID;
using engine::PositionComponent;
using engine::Registry;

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

bool isAreaBlocked(const Registry& registry, const SpatialIndex& index, const Volume& volume, EntityID self)
{
    return index.query(volume.footprint, [&](EntityID id) {
        if (id == self)
            return false;
        const auto* collision = registry.get<CollisionComponent>(id);
        const auto* position = registry.get<PositionComponent>(id);
        if (!collision || !position || !collision->solid)
            return false; // destroyed since the rebuild, or a trigger (ground items, warps): never blocks
        return volume.intersects(volumeOf(*collision, position->x, position->y));
    });
}

}

} // namespace pokemon_rpg
