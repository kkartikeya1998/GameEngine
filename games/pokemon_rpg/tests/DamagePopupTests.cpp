// Tests for DamagePopup (pokemon_rpg/state/DamagePopup.h): the text and colour of
// the popup above a hit combatant (B08).
#include <doctest/doctest.h>

#include "pokemon_rpg/state/DamagePopup.h"

namespace pokemon_rpg
{
using engine::Color;

TEST_SUITE("DamagePopup")
{
    TEST_CASE("the amount, with super effective, not very effective or no effect")
    {
        CHECK(DamagePopup::of(12, 1.f).text == "-12");
        CHECK(DamagePopup::of(24, 2.f).text == "-24 super effective!");
        CHECK(DamagePopup::of(24, 4.f).text == "-24 super effective!");
        CHECK(DamagePopup::of(5, 0.5f).text == "-5 not very effective");
        CHECK(DamagePopup::of(0, 0.f).text == "no effect");
    }

    TEST_CASE("a plain hit is white, and super effective stands out from not very effective")
    {
        CHECK(DamagePopup::of(12, 1.f).color == Color::White);
        CHECK(DamagePopup::of(24, 2.f).color != DamagePopup::of(12, 1.f).color);
        CHECK(DamagePopup::of(24, 2.f).color != DamagePopup::of(5, 0.5f).color);
    }
}

} // namespace pokemon_rpg
