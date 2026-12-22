#pragma once

#include <limits>

#include "engine/math/AABB.h"

namespace engine
{
// A box on the ground plane (the footprint: width along x, `height` its depth
// along y), and an optional vertical extent: its bottom is offsetZ above the
// entity's feet and it is sizeZ tall, unbounded by default. How high the feet are
// is the game's to say (engine/physics: Boxes::volumeOf). Games without heights ignore it.
struct CollisionComponent {
    float offsetX = 0.f;
    float offsetY = 0.f;
    float width = 0.f;
    float height = 0.f;
    bool solid = true; // false = trigger-only (pickups, warps) — never blocks movement
    float offsetZ = 0.f;
    float sizeZ = std::numeric_limits<float>::infinity();

    CollisionComponent() = default;
    CollisionComponent(float offsetX, float offsetY, float width, float height, bool solid = true)
        : offsetX(offsetX), offsetY(offsetY), width(width), height(height), solid(solid)
    {}

    AABB resolve(float worldX, float worldY) const {
        return AABB{
            worldX - width / 2.f + offsetX,
            worldY - height + offsetY,
            width,
            height
        };
    }
};

} // namespace engine
