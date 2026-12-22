#include "pokemon_rpg/ecs/collision/CollisionQuery.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "pokemon_rpg/ecs/collision/BodyRules.h"
#include "pokemon_rpg/ecs/movement/ElevationQuery.h"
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
        if (!volume.intersects(other) || BodyRules::passEachOther(registry, self, id))
            return false;
        return !(from && BodyRules::isMover(registry, id) && from->intersects(other));
    });
}

Support supportUnder(const Registry& registry, const SpatialIndex& index, const Volume& volume, EntityID self)
{
    Support support; // the ground: a top must be above it to count
    index.query(volume.footprint, [&](EntityID id) {
        if (id == self)
            return false;
        const auto* collision = registry.get<CollisionComponent>(id);
        const auto* position = registry.get<PositionComponent>(id);
        if (!collision || !position || !BodyRules::canStandOn(registry, id))
            return false;
        const Volume box = volumeOf(*collision, position->x, position->y, ElevationQuery::zOf(registry, id));
        const float top = box.span.top;
        // Unbounded boxes have no top to stand on; a top above the feet is in the way, not under them.
        if (top == kUnbounded || top > volume.span.bottom || !volume.footprint.intersects(box.footprint))
            return false;
        if (top > support.top)
            support = Support{id, top};
        return false;
    });
    return support;
}

}

} // namespace pokemon_rpg
