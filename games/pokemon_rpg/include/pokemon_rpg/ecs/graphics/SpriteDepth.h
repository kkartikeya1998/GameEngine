#pragma once
#include <algorithm>

#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "pokemon_rpg/world/Floor.h"

namespace pokemon_rpg
{
// The depth (world y) an entity's sprite is sorted by within its layer: its
// position, moved by the sprite's sort offset. The collider plays no part.
inline float spriteDepth(const engine::SpriteAssetComponent &sprite, const engine::PositionComponent &position)
{
    return position.y + sprite.sortOffset;
}

// How far in front of what it stands on, or is over, an entity with an
// elevation is drawn (world px of depth, docs/10_height H04): the ε of the depth
// rule. One world px: far above float precision at any map's size (a float's
// step is below 0.002 px under 16384 px), and below one image px at the
// sprites' scales, so it only changes the order against what is within a
// pixel of the box's own depth. Its shadow there is drawn at half of it, so
// between the box and the entity.
inline constexpr float kFloorDepthStep = 1.f;

// The depth of an entity whose floor is `floor` (docs/10_height, *The model* 6):
// max(its spriteDepth, floor.depth + kFloorDepthStep), so a jumper over a box,
// or one standing on it, draws in front of it. On the map's ground the floor's
// depth is -inf and this is spriteDepth.
inline float spriteDepth(const engine::SpriteAssetComponent &sprite, const engine::PositionComponent &position,
                         const Floor &floor)
{
    return std::max(spriteDepth(sprite, position), floor.depth + kFloorDepthStep);
}

} // namespace pokemon_rpg
