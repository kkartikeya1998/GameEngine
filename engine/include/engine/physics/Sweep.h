#pragma once
#include <optional>

#include "engine/math/AABB.h"
#include "engine/math/Vec2.h"

namespace engine
{
// ---------------------------------------------------------------------------
// Sweep — a box on its way, against one that stands still. Pure.
// ---------------------------------------------------------------------------
namespace Sweep
{
    // The fraction t in [0, 1] of `delta` at which `box`, moved by t · delta,
    // first touches `other`: there they are edge to edge. 0 if they overlap
    // already, which is a hit too, so ask whether there is a value and not
    // whether it is above 0. None if they don't meet on the way.
    std::optional<float> entry(const AABB &box, Vec2f delta, const AABB &other);

    // The box around `box` and `box` moved by delta: where to look for what it may meet.
    AABB covering(const AABB &box, Vec2f delta);
}

} // namespace engine
