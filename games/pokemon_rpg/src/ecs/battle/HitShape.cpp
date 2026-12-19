#include "pokemon_rpg/ecs/battle/HitShape.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>

namespace pokemon_rpg
{
using engine::AABB;
using engine::Vec2f;

namespace HitShape
{
bool ellipseOverlaps(Vec2f centre, Vec2f radii, const AABB &box)
{
    if (radii.x <= 0.f || radii.y <= 0.f)
        return false;
    // The box's nearest point, measured in radii: the ellipse is then a circle of 1.
    const float dx = (std::clamp(centre.x, box.x, box.x + box.width) - centre.x) / radii.x;
    const float dy = (std::clamp(centre.y, box.y, box.y + box.height) - centre.y) / radii.y;
    return dx * dx + dy * dy < 1.f;
}

bool convexOverlaps(std::span<const Vec2f> corners, const AABB &box)
{
    const Quad boxCorners{Vec2f{box.x, box.y}, Vec2f{box.x + box.width, box.y},
                          Vec2f{box.x + box.width, box.y + box.height}, Vec2f{box.x, box.y + box.height}};
    // Two convex shapes are apart if the line along a side of one of them separates them.
    const auto separates = [&](Vec2f axis)
    {
        const auto range = [axis](std::span<const Vec2f> points)
        {
            float low = points[0].x * axis.x + points[0].y * axis.y;
            float high = low;
            for (const Vec2f &p : points)
            {
                low = std::min(low, p.x * axis.x + p.y * axis.y);
                high = std::max(high, p.x * axis.x + p.y * axis.y);
            }
            return Vec2f{low, high};
        };
        const Vec2f a = range(corners);
        const Vec2f b = range(boxCorners);
        return a.y <= b.x || b.y <= a.x;
    };
    if (separates({1.f, 0.f}) || separates({0.f, 1.f}))
        return false;
    for (std::size_t i = 0; i < corners.size(); ++i)
    {
        const Vec2f from = corners[i];
        const Vec2f to = corners[(i + 1) % corners.size()];
        if (from != to && separates({from.y - to.y, to.x - from.x})) // a side without a length has no line
            return false;
    }
    return true;
}

Quad boxTowards(Vec2f from, Vec2f dir, float length, float width)
{
    const Vec2f along = dir * length;
    const Vec2f half = Vec2f{-dir.y, dir.x} * (width / 2.f);
    return {from - half, from - half + along, from + half + along, from + half};
}

std::vector<Vec2f> ellipseEdge(Vec2f centre, Vec2f radii, float spacing)
{
    const float around = 2.f * std::numbers::pi_v<float>;
    const int count = std::max(8, static_cast<int>(std::ceil(around * std::max(radii.x, radii.y) / spacing)));
    std::vector<Vec2f> points;
    for (int i = 0; i < count; ++i)
    {
        const float angle = around * static_cast<float>(i) / static_cast<float>(count);
        points.push_back({centre.x + radii.x * std::cos(angle), centre.y + radii.y * std::sin(angle)});
    }
    return points;
}

std::vector<Vec2f> convexEdge(std::span<const Vec2f> corners, float spacing)
{
    std::vector<Vec2f> points;
    for (std::size_t i = 0; i < corners.size(); ++i)
    {
        const Vec2f from = corners[i];
        const Vec2f to = corners[(i + 1) % corners.size()];
        const int count = std::max(1, static_cast<int>(std::ceil(std::hypot(to.x - from.x, to.y - from.y) / spacing)));
        for (int k = 0; k < count; ++k)
        {
            const float t = static_cast<float>(k) / static_cast<float>(count);
            points.push_back({from.x + (to.x - from.x) * t, from.y + (to.y - from.y) * t});
        }
    }
    return points;
}
} // namespace HitShape

} // namespace pokemon_rpg
