#pragma once
#include <array>
#include <vector>

#include "engine/math/AABB.h"
#include "engine/math/Vec2.h"

namespace pokemon_rpg
{
// ---------------------------------------------------------------------------
// HitShape — footprints of moves that aren't boxes, against a target's, which
// is. Shapes that only touch don't overlap, as with AABB. Pure.
// ---------------------------------------------------------------------------
namespace HitShape
{
    using Triangle = std::array<engine::Vec2f, 3>;

    // An upright ellipse, `radii` to the sides and up and down. Without an area it overlaps nothing.
    bool ellipseOverlaps(engine::Vec2f centre, engine::Vec2f radii, const engine::AABB &box);

    // The corners in either order.
    bool triangleOverlaps(const Triangle &triangle, const engine::AABB &box);

    // Points on the edge, at most about `spacing` apart, for drawing it; a triangle's corners are among them.
    std::vector<engine::Vec2f> ellipseEdge(engine::Vec2f centre, engine::Vec2f radii, float spacing);
    std::vector<engine::Vec2f> triangleEdge(const Triangle &triangle, float spacing);
}

} // namespace pokemon_rpg
