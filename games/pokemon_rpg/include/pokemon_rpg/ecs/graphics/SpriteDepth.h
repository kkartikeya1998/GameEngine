#pragma once
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"

namespace pokemon_rpg
{
// The depth (world y) an entity's sprite is sorted by within its layer: its
// position, moved by the sprite's sort offset. The collider plays no part.
inline float spriteDepth(const engine::SpriteAssetComponent &sprite, const engine::PositionComponent &position)
{
    return position.y + sprite.sortOffset;
}

} // namespace pokemon_rpg
