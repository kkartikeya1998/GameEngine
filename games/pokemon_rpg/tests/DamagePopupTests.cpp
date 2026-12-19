// Tests for DamagePopup (pokemon_rpg/state/DamagePopup.h): what pops up above a
// hit combatant (B08), and each decorator by itself (effect_improvements EI04).
#include <doctest/doctest.h>

#include "pokemon_rpg/state/DamagePopup.h"

namespace pokemon_rpg
{
using engine::Color;

TEST_SUITE("DamagePopup")
{
    TEST_CASE("a plain hit is its number alone, white")
    {
        const DamagePopup::HitPopup plain = DamagePopup::of({12, 1.f});
        CHECK(plain.number == "-12");
        CHECK(plain.label.empty());
        CHECK(plain.color == Color::White);
        CHECK(plain.size == DamagePopup::kPlainSize);
    }

    TEST_CASE("a super effective hit is larger and says so, a not very effective one smaller, each in its own colour")
    {
        const DamagePopup::HitPopup plain = DamagePopup::of({12, 1.f});
        const DamagePopup::HitPopup strong = DamagePopup::of({24, 2.f});
        CHECK(strong.number == "-24");
        CHECK(strong.label == "Super effective!");
        CHECK(strong.size > plain.size);
        CHECK(strong.color != plain.color);
        CHECK(DamagePopup::of({24, 4.f}).label == "Super effective!");

        const DamagePopup::HitPopup weak = DamagePopup::of({5, 0.5f});
        CHECK(weak.number == "-5");
        CHECK(weak.label == "Not very effective");
        CHECK(weak.size < plain.size);
        CHECK(weak.color != plain.color);
        CHECK(weak.color != strong.color);
    }

    TEST_CASE("a hit without effect has no number, and neither the words nor the colour of a weak one")
    {
        const DamagePopup::HitPopup none = DamagePopup::of({0, 0.f});
        CHECK(none.number.empty());
        CHECK(none.label == "No effect");
        CHECK(none.color != DamagePopup::of({5, 0.5f}).color);
    }

    TEST_CASE("every damage popup has a border, whatever the hit")
    {
        for (const float effectiveness : {0.f, 0.5f, 1.f, 2.f})
        {
            CAPTURE(effectiveness);
            CHECK(DamagePopup::of({7, effectiveness}).edge == TextEdge::Border);
        }
    }

    TEST_CASE("a decorator changes only what it knows")
    {
        const DamagePopup::HitPopup start{"-9", "a line", Color::Green, 40, TextEdge::None};

        const DamagePopup::HitPopup bordered = DamagePopup::withBorder(start, {9, 2.f});
        CHECK(bordered.edge == TextEdge::Border);
        CHECK(bordered.number == start.number);
        CHECK(bordered.label == start.label);
        CHECK(bordered.color == start.color);
        CHECK(bordered.size == start.size);

        for (const DamagePopup::Decorator decorate : {&DamagePopup::withEffectiveness, &DamagePopup::withImmunity})
        {
            const DamagePopup::HitPopup same = decorate(start, {9, 1.f}); // a plain hit: nothing to add
            CHECK(same.number == start.number);
            CHECK(same.label == start.label);
            CHECK(same.color == start.color);
            CHECK(same.size == start.size);
            CHECK(same.edge == start.edge);
        }
    }
}

} // namespace pokemon_rpg
