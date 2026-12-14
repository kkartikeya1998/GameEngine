#pragma once
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/math/AABB.h"

// The depth (world y) an entity's sprite is sorted by within its layer. An
// entity made from a prefab uses its sort offset. The others use the bottom
// of their collider, or their position without one; that rule goes away with
// the archetypes (A09). `collision` may be null.
inline float spriteDepth(const SpriteAssetComponent &sprite, const PositionComponent &position,
                         const CollisionComponent *collision)
{
    if (sprite.sortOffset)
        return position.y + *sprite.sortOffset;
    if (!collision)
        return position.y;
    const AABB box = collision->resolve(position.x, position.y);
    return box.y + box.height;
}
