#include "engine/physics/Boxes.h"

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"

namespace engine::Boxes
{

std::optional<AABB> boxOf(const Registry &registry, EntityID id)
{
    const auto *position = registry.get<PositionComponent>(id);
    const auto *collider = registry.get<CollisionComponent>(id);
    if (!position || !collider)
        return std::nullopt;
    return collider->resolve(position->x, position->y);
}

ZSpan spanOf(const CollisionComponent *collider, float z)
{
    if (!collider)
        return ZSpan{z, kUnbounded};
    const float bottom = z + collider->offsetZ;
    return ZSpan{bottom, bottom + collider->sizeZ};
}

Volume volumeOf(const CollisionComponent &collider, float x, float y, float z)
{
    return Volume{collider.resolve(x, y), spanOf(&collider, z)};
}

Volume volumeOf(const CollisionComponent *collider, float x, float y, float z)
{
    return collider ? volumeOf(*collider, x, y, z) : Volume{AABB{x, y, 0.f, 0.f}, spanOf(nullptr, z)};
}

} // namespace engine::Boxes
