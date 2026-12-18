// Tests for BattleVenue (pokemon_rpg/domain/battle/BattleVenue.h): where the two
// sides of a led battle start in its field (trainer_battle T06a, D152).
#include <doctest/doctest.h>

#include "pokemon_rpg/domain/battle/BattleVenue.h"

namespace pokemon_rpg
{
using engine::FloatRect;
using engine::Vec2f;

TEST_SUITE("BattleVenue")
{
    TEST_CASE("the sides face each other along the longer side, a quarter from its edges, the opponents on the leader's side")
    {
        const FloatRect wide{{100.f, 200.f}, {400.f, 200.f}}; // the middle is (300, 300)
        const BattleVenue left = BattleVenue::inField(wide, {50.f, 300.f});
        CHECK(left.area.shape == BattleArea::Shape::Rectangle);
        CHECK(left.area.bounds() == wide);
        CHECK(left.opponentPlace == Vec2f{200.f, 300.f});
        CHECK(left.playerPlace == Vec2f{400.f, 300.f});

        // Above or below it only the side along the longer axis counts.
        const BattleVenue right = BattleVenue::inField(wide, {310.f, 1000.f});
        CHECK(right.opponentPlace == Vec2f{400.f, 300.f});
        CHECK(right.playerPlace == Vec2f{200.f, 300.f});

        const FloatRect tall{{0.f, 0.f}, {200.f, 400.f}}; // the middle is (100, 200)
        const BattleVenue below = BattleVenue::inField(tall, {-90.f, 210.f});
        CHECK(below.opponentPlace == Vec2f{100.f, 300.f});
        CHECK(below.playerPlace == Vec2f{100.f, 100.f});
        const BattleVenue above = BattleVenue::inField(tall, {-90.f, 190.f});
        CHECK(above.opponentPlace == Vec2f{100.f, 100.f});
        CHECK(above.playerPlace == Vec2f{100.f, 300.f});
    }

    TEST_CASE("in a square field along the axis on which the leader is farther from the middle, sideways if neither")
    {
        const FloatRect square{{0.f, 0.f}, {400.f, 400.f}}; // the middle is (200, 200)
        const auto opponentPlace = [&](Vec2f leader) { return BattleVenue::inField(square, leader).opponentPlace; };
        CHECK(opponentPlace({-20.f, 100.f}) == Vec2f{100.f, 200.f});  // 220 left, 100 up
        CHECK(opponentPlace({420.f, 100.f}) == Vec2f{300.f, 200.f});
        CHECK(opponentPlace({100.f, -20.f}) == Vec2f{200.f, 100.f});  // 100 left, 220 up
        CHECK(opponentPlace({100.f, 420.f}) == Vec2f{200.f, 300.f});
        CHECK(opponentPlace({-20.f, 420.f}) == Vec2f{100.f, 200.f});  // 220 both ways
    }

    TEST_CASE("with a leader level with the middle the opponents are on the right, or at the top")
    {
        CHECK(BattleVenue::inField({{0.f, 0.f}, {400.f, 200.f}}, {200.f, -20.f}).opponentPlace == Vec2f{300.f, 100.f});
        CHECK(BattleVenue::inField({{0.f, 0.f}, {200.f, 400.f}}, {-20.f, 200.f}).opponentPlace == Vec2f{100.f, 100.f});
        CHECK(BattleVenue::inField({{0.f, 0.f}, {400.f, 400.f}}, {200.f, 200.f}).opponentPlace == Vec2f{300.f, 200.f});
    }
}

} // namespace pokemon_rpg
