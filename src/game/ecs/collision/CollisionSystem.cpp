#include "game/ecs/collision/CollisionSystem.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"

namespace CollisionSystem {

bool isAreaBlocked(Registry& registry, const AABB& box, EntityID self)
{
    bool blocked = false;
    registry.each<CollisionComponent, PositionComponent>(
        [&](EntityID id, const CollisionComponent& collision, const PositionComponent& position) {
            if (blocked || id == self)
                return;
            if (!collision.solid)
                return; // triggers (ground items, warps) never block movement

            if (box.intersects(collision.resolve(position.x, position.y)))
                blocked = true;
        });
    return blocked;
}

}