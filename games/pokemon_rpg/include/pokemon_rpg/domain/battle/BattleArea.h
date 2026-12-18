#pragma once
#include "engine/math/Vec2.h"

namespace pokemon_rpg
{
// Where a running battle takes place (group_battle G08, D139): a circle on the
// ground plane, in world px. BattleDirector::area() gives it. It says nothing
// about the look (BattleAreaConfig, BattleAreaRenderer), so a rule and a drawing
// ask the same circle: "is this item inside?" is contains(its position).
struct BattleArea
{
    engine::Vec2f center;
    float radius = 0.f;

    // Whether the ground point (an entity's position) is inside; the edge is.
    constexpr bool contains(engine::Vec2f point) const
    {
        const float dx = point.x - center.x;
        const float dy = point.y - center.y;
        return dx * dx + dy * dy <= radius * radius;
    }
};

} // namespace pokemon_rpg
