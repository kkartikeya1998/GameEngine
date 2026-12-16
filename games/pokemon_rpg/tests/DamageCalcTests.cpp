// Tests for DamageCalc (pokemon_rpg/domain/battle/DamageCalc.h): the damage formula
// with fixed inputs, the type chart product, STAB and the roll (B08).
#include <doctest/doctest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "engine/utility/Random.h"
#include "pokemon_rpg/content/metadata/TypeInfo.h"
#include "pokemon_rpg/domain/battle/DamageCalc.h"

namespace pokemon_rpg
{
using engine::Random;

namespace
{
    // Level 5, power 40, Attack = Defense, no modifiers: (4 · 40 · 1 / 50) + 2 = 5.
    DamageInput plain()
    {
        DamageInput in;
        in.level = 5;
        in.power = 40;
        in.attack = 10;
        in.defense = 10;
        return in;
    }

    TypeInfo fire()
    {
        TypeInfo type;
        type.name = "Fire";
        type.strong = {"grass"};
        type.weak = {"fire", "water"};
        type.immune = {"ghost"};
        return type;
    }
}

TEST_SUITE("DamageCalc")
{
    TEST_CASE("the formula in integer steps, then the modifiers, rounded down")
    {
        CHECK(DamageCalc::damage(plain()) == 5);

        DamageInput strong = plain();
        strong.attack = 30; // 4 · 40 · 3 = 480, / 50 = 9, + 2
        CHECK(DamageCalc::damage(strong) == 11);

        DamageInput high = plain();
        high.level = 50; // (2·50/5 + 2) = 22: 22 · 40 / 50 = 17, + 2
        CHECK(DamageCalc::damage(high) == 19);

        DamageInput rolled = strong;
        rolled.roll = 0.85f; // 11 · 0.85 = 9.35
        CHECK(DamageCalc::damage(rolled) == 9);
    }

    TEST_CASE("STAB is x1.5, and the type multiplier x2, x0.5 or x0")
    {
        DamageInput in = plain();
        in.stab = 1.5f;
        CHECK(DamageCalc::damage(in) == 7); // 7.5
        in.stab = 1.f;
        in.effectiveness = 2.f;
        CHECK(DamageCalc::damage(in) == 10);
        in.effectiveness = 0.5f;
        CHECK(DamageCalc::damage(in) == 2); // 2.5
        in.effectiveness = 0.f;
        CHECK(DamageCalc::damage(in) == 0); // immune: nothing, not the minimum
    }

    TEST_CASE("a hit that isn't immune does at least 1, and a Defense of 0 counts as 1")
    {
        DamageInput weak;
        weak.level = 1;
        weak.power = 1;
        weak.attack = 1;
        weak.defense = 255;
        weak.effectiveness = 0.25f;
        weak.roll = 0.85f; // 2 · 0.25 · 0.85 = 0.425
        CHECK(DamageCalc::damage(weak) == 1);

        DamageInput noDefense = plain();
        noDefense.defense = 0;
        CHECK(DamageCalc::damage(noDefense) == DamageCalc::damage([] { DamageInput in = plain(); in.defense = 1; return in; }()));
    }

    TEST_CASE("physical and special inputs are just the stats given: the director picks them")
    {
        DamageInput physical = plain(); // Attack 10 vs Defense 10
        DamageInput special = plain();
        special.attack = 20; // Sp. Attack 20 vs Sp. Defense 10
        CHECK(DamageCalc::damage(special) > DamageCalc::damage(physical));
    }

    TEST_CASE("effectiveness multiplies over the target's types")
    {
        const TypeInfo type = fire();
        const std::vector<std::string> grass{"grass"};
        const std::vector<std::string> grassNormal{"grass", "normal"};
        const std::vector<std::string> waterFire{"water", "fire"};
        const std::vector<std::string> grassWater{"grass", "water"};
        const std::vector<std::string> ghostGrass{"ghost", "grass"};
        CHECK(DamageCalc::effectiveness(type, grass) == 2.f);
        CHECK(DamageCalc::effectiveness(type, grassNormal) == 2.f);
        CHECK(DamageCalc::effectiveness(type, waterFire) == 0.25f);
        CHECK(DamageCalc::effectiveness(type, grassWater) == 1.f);
        CHECK(DamageCalc::effectiveness(type, ghostGrass) == 0.f);
        CHECK(DamageCalc::effectiveness(type, std::vector<std::string>{}) == 1.f);
    }

    TEST_CASE("STAB when the move's type is one of the attacker's")
    {
        const std::vector<std::string> fireNormal{"fire", "normal"};
        CHECK(DamageCalc::stabFor("normal", fireNormal) == 1.5f);
        CHECK(DamageCalc::stabFor("grass", fireNormal) == 1.f);
    }

    TEST_CASE("the roll is in 0.85..1.00")
    {
        Random random{42};
        float low = 1.f;
        float high = 0.f;
        for (int i = 0; i < 2000; ++i)
        {
            const float roll = DamageCalc::roll(random);
            low = std::min(low, roll);
            high = std::max(high, roll);
        }
        CHECK(low == doctest::Approx(0.85f));
        CHECK(high == doctest::Approx(1.f));
    }
}

} // namespace pokemon_rpg
