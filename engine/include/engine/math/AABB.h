#pragma once

namespace engine
{
// Axis-aligned bounding box in world pixels; (x, y) is the top-left corner.
struct AABB {
    float x, y;
    float width, height;

    bool intersects(const AABB& other) const {
        return x < other.x + other.width  && x + width  > other.x &&
               y < other.y + other.height && y + height > other.y;
    }
};

} // namespace engine
