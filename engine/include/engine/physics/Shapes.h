#pragma once
#include <array>
#include <span>
#include <vector>

#include "engine/math/AABB.h"
#include "engine/math/Vec2.h"

namespace engine
{
// ---------------------------------------------------------------------------
// Shapes — footprints that aren't boxes, against one that is. Shapes that only
// touch don't overlap, as with AABB. Pure.
// ---------------------------------------------------------------------------
namespace Shapes
{
    // Their corners in order around them, either way round.
    using Triangle = std::array<Vec2f, 3>;
    using Quad = std::array<Vec2f, 4>;

    // An upright ellipse, `radii` to the sides and up and down. Without an area it overlaps nothing.
    bool ellipseOverlaps(Vec2f centre, Vec2f radii, const AABB &box);

    // Any shape without a dent, by its corners (a Triangle, a Quad).
    bool convexOverlaps(std::span<const Vec2f> corners, const AABB &box);

    // A box turned to the unit vector `dir`: it begins at `from`, the middle of its near side,
    // and reaches `length` that way; `width` is across it.
    Quad boxTowards(Vec2f from, Vec2f dir, float length, float width);

    // Points on the edge, at most about `spacing` apart, for drawing it; all `corners` are among them.
    std::vector<Vec2f> ellipseEdge(Vec2f centre, Vec2f radii, float spacing);
    std::vector<Vec2f> convexEdge(std::span<const Vec2f> corners, float spacing);
}

} // namespace engine
