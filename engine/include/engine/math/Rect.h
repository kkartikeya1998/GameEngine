#pragma once

#include <algorithm>

#include "engine/math/Vec2.h"

namespace engine
{
// ---------------------------------------------------------------------------
// Rect<T> — an axis-aligned rectangle: top-left position and size, the same
// layout as the backend's rect type (D34). A rect with a negative size is
// not normalised: contains/intersects treat it as empty.
// ---------------------------------------------------------------------------
template <typename T>
struct Rect
{
    Vec2<T> position{};
    Vec2<T> size{};

    constexpr Rect() = default;
    constexpr Rect(Vec2<T> topLeft, Vec2<T> extent) : position(topLeft), size(extent) {}

    // Half-open: the right and bottom edges are outside.
    constexpr bool contains(Vec2<T> point) const
    {
        return point.x >= position.x && point.x < position.x + size.x &&
               point.y >= position.y && point.y < position.y + size.y;
    }

    // True if the interiors overlap (touching edges don't count).
    constexpr bool intersects(const Rect &other) const
    {
        return std::max(position.x, other.position.x) < std::min(position.x + size.x, other.position.x + other.size.x) &&
               std::max(position.y, other.position.y) < std::min(position.y + size.y, other.position.y + other.size.y);
    }

    friend constexpr bool operator==(const Rect &, const Rect &) = default;
};

using IntRect = Rect<int>;
using FloatRect = Rect<float>;

} // namespace engine
