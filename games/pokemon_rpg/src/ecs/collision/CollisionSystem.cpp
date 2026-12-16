#include "pokemon_rpg/ecs/collision/CollisionSystem.h"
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

namespace CollisionSystem {

bool isAreaBlocked(const Registry& registry, const SpatialIndex& index, const AABB& box, EntityID self)
{
    return index.query(box, [&](EntityID id) {
        if (id == self)
            return false;
        const auto* collision = registry.get<CollisionComponent>(id);
        const auto* position = registry.get<PositionComponent>(id);
        if (!collision || !position || !collision->solid)
            return false; // destroyed since the rebuild, or a trigger (ground items, warps): never blocks
        return box.intersects(collision->resolve(position->x, position->y));
    });
}

}

} // namespace pokemon_rpg
