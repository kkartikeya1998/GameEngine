#include "engine/physics/Sweep.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace engine::Sweep
{
namespace
{
    constexpr float kInf = std::numeric_limits<float>::infinity();

    // Entry and exit times on one axis: [a, a + aSize] moving by d against [b, b + bSize].
    bool axisTimes(float a, float aSize, float d, float b, float bSize, float &enter, float &exit)
    {
        if (d > 0.f)
        {
            enter = (b - (a + aSize)) / d;
            exit = (b + bSize - a) / d;
        }
        else if (d < 0.f)
        {
            enter = (b + bSize - a) / d;
            exit = (b - (a + aSize)) / d;
        }
        else
        {
            if (!(a < b + bSize && a + aSize > b))
                return false; // never overlaps on this axis
            enter = -kInf;
            exit = kInf;
        }
        return true;
    }
}

std::optional<float> entry(const AABB &box, Vec2f delta, const AABB &other)
{
    if (box.intersects(other))
        return 0.f;
    float enterX = 0.f, exitX = 0.f, enterY = 0.f, exitY = 0.f;
    if (!axisTimes(box.x, box.width, delta.x, other.x, other.width, enterX, exitX) ||
        !axisTimes(box.y, box.height, delta.y, other.y, other.height, enterY, exitY))
        return std::nullopt;
    const float enter = std::max(enterX, enterY);
    const float exit = std::min(exitX, exitY);
    if (enter < exit && enter >= 0.f && enter <= 1.f)
        return enter;
    return std::nullopt;
}

AABB covering(const AABB &box, Vec2f delta)
{
    return AABB{std::min(box.x, box.x + delta.x), std::min(box.y, box.y + delta.y), box.width + std::abs(delta.x),
                box.height + std::abs(delta.y)};
}

} // namespace engine::Sweep
