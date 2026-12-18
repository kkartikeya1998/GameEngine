#pragma once
#include <algorithm>
#include <cstdint>

#include "engine/math/AABB.h"
#include "engine/math/Rect.h"
#include "engine/math/Vec2.h"

namespace pokemon_rpg
{
// Where a running battle takes place (group_battle G08, G09, D139, D141): a
// circle or a rectangle on the ground plane, in world px. BattleDirector::area()
// gives it. It says nothing about the look (BattleAreaConfig, BattleAreaRenderer),
// so a rule and a drawing ask the same area: "is this item inside?" is
// contains(its position), whatever the shape.
struct BattleArea
{
    enum class Shape : std::uint8_t
    {
        Circle,
        Rectangle
    };

    Shape shape = Shape::Circle;
    engine::Vec2f center;
    engine::Vec2f halfSize; // from the centre to the edges; a circle's radius, twice

    static constexpr BattleArea circle(engine::Vec2f center, float radius)
    {
        return BattleArea{Shape::Circle, center, {radius, radius}};
    }
    static constexpr BattleArea rectangle(const engine::FloatRect &box)
    {
        const engine::Vec2f half{box.size.x / 2.f, box.size.y / 2.f};
        return BattleArea{Shape::Rectangle, {box.position.x + half.x, box.position.y + half.y}, half};
    }

    constexpr float radius() const { return halfSize.x; } // a circle's

    // The rectangle itself, or the box around the circle.
    constexpr engine::FloatRect bounds() const
    {
        return {{center.x - halfSize.x, center.y - halfSize.y}, {2.f * halfSize.x, 2.f * halfSize.y}};
    }

    // Whether the ground point (an entity's position) is inside; the edge is.
    constexpr bool contains(engine::Vec2f point) const
    {
        const float dx = point.x - center.x;
        const float dy = point.y - center.y;
        if (shape == Shape::Circle)
            return dx * dx + dy * dy <= radius() * radius();
        return dx >= -halfSize.x && dx <= halfSize.x && dy >= -halfSize.y && dy <= halfSize.y;
    }

    // Whether all of the box is inside; it may touch the edge.
    constexpr bool containsBox(const engine::AABB &box) const
    {
        // Both shapes are convex: all of the box is inside if its corners are.
        return contains(engine::Vec2f{box.x, box.y}) && contains(engine::Vec2f{box.x + box.width, box.y}) &&
               contains(engine::Vec2f{box.x, box.y + box.height}) &&
               contains(engine::Vec2f{box.x + box.width, box.y + box.height});
    }

    // Whether any of the box is inside; touching the edge from outside isn't.
    constexpr bool overlapsBox(const engine::AABB &box) const
    {
        // From the centre to the box's nearest point.
        const float dx = std::clamp(center.x, box.x, box.x + box.width) - center.x;
        const float dy = std::clamp(center.y, box.y, box.y + box.height) - center.y;
        if (shape == Shape::Circle)
            return dx * dx + dy * dy < radius() * radius();
        return dx > -halfSize.x && dx < halfSize.x && dy > -halfSize.y && dy < halfSize.y;
    }
};

} // namespace pokemon_rpg
