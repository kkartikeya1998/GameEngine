#pragma once
#include <array>
#include <span>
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
    // Their corners in order around them, either way round.
    using Triangle = std::array<engine::Vec2f, 3>;
    using Quad = std::array<engine::Vec2f, 4>;

    // An upright ellipse, `radii` to the sides and up and down. Without an area it overlaps nothing.
    bool ellipseOverlaps(engine::Vec2f centre, engine::Vec2f radii, const engine::AABB &box);

    // Any shape without a dent, by its corners (a Triangle, a Quad).
    bool convexOverlaps(std::span<const engine::Vec2f> corners, const engine::AABB &box);

    // A box turned to the unit vector `dir`: it begins at `from`, the middle of its near side,
    // and reaches `length` that way; `width` is across it.
    Quad boxTowards(engine::Vec2f from, engine::Vec2f dir, float length, float width);

    // Points on the edge, at most about `spacing` apart, for drawing it; all `corners` are among them.
    std::vector<engine::Vec2f> ellipseEdge(engine::Vec2f centre, engine::Vec2f radii, float spacing);
    std::vector<engine::Vec2f> convexEdge(std::span<const engine::Vec2f> corners, float spacing);
}

} // namespace pokemon_rpg
