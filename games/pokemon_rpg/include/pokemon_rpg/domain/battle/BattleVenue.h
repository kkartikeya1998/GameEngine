#pragma once

#include "engine/math/Rect.h"
#include "engine/math/Vec2.h"
#include "pokemon_rpg/domain/battle/BattleArea.h"

namespace pokemon_rpg
{
// Where a battle takes place when not simply where it began (trainer_battle
// T01, D147). Data only: the stage (IBattleStage) puts both sides there.
// A separate battlefield would add the map it is on.
struct BattleVenue
{
    BattleArea area;             // it never moves (D141)
    engine::Vec2f playerPlace;   // where each side starts, world px
    engine::Vec2f opponentPlace; // also where the next opponent is sent out

    // In `field` (world px) against a team whose leader stands at `leader`
    // (D152): the sides face each other along the field's longer side, each a
    // quarter of it from its edge and in the middle of the other, the opponents
    // on the leader's side. In a square field along the axis on which the
    // leader is farther from the middle, sideways if neither. With a leader level
    // with the middle the opponents are on the right, or at the top.
    static constexpr BattleVenue inField(const engine::FloatRect &field, engine::Vec2f leader)
    {
        const BattleArea area = BattleArea::rectangle(field);
        const float dx = leader.x - area.center.x;
        const float dy = leader.y - area.center.y;
        const auto size = [](float v) { return v < 0.f ? -v : v; };
        const bool sideways = field.size.x == field.size.y ? size(dx) >= size(dy) : field.size.x > field.size.y;
        const engine::Vec2f toOpponents = sideways ? engine::Vec2f{(dx < 0.f ? -0.25f : 0.25f) * field.size.x, 0.f}
                                                   : engine::Vec2f{0.f, (dy > 0.f ? 0.25f : -0.25f) * field.size.y};
        return BattleVenue{area,
                           {area.center.x - toOpponents.x, area.center.y - toOpponents.y},
                           {area.center.x + toOpponents.x, area.center.y + toOpponents.y}};
    }
};

} // namespace pokemon_rpg
