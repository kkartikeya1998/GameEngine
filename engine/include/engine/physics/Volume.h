#pragma once

#include <limits>

#include "engine/math/AABB.h"

namespace engine
{
// The top of a box that has no height: it reaches every z.
inline constexpr float kUnbounded = std::numeric_limits<float>::infinity();

// A vertical extent, in world px above the ground. Spans that only
// touch don't overlap, as with AABB.
struct ZSpan
{
    float bottom = 0.f;
    float top = kUnbounded;

    constexpr bool overlaps(const ZSpan &other) const { return bottom < other.top && other.bottom < top; }
};

// ---------------------------------------------------------------------------
// Volume — a box in three dimensions: a footprint on the ground plane and a
// vertical span. Two volumes collide when both overlap. Built from an entity's
// collider by Boxes::volumeOf; a span left at its default reaches every height,
// so without heights two volumes collide exactly when their footprints do.
// ---------------------------------------------------------------------------
struct Volume
{
    AABB footprint{};
    ZSpan span;

    Volume() = default;
    // Explicit, so code written for 2D boxes doesn't turn into volumes unseen.
    explicit Volume(const AABB &footprint, ZSpan span = {}) : footprint(footprint), span(span) {}

    bool intersects(const Volume &other) const
    {
        return footprint.intersects(other.footprint) && span.overlaps(other.span);
    }
};

} // namespace engine
