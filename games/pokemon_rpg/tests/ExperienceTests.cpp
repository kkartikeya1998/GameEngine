// Tests for the exp curves and the wild yield (pokemon_rpg/ecs/battle/Experience.h, E03).
#include <doctest/doctest.h>

#include "pokemon_rpg/ecs/battle/Experience.h"

namespace pokemon_rpg
{
TEST_SUITE("Experience")
{
    TEST_CASE("every curve starts level 1 at 0 exp")
    {
        for (const Growth growth : {Growth::Fast, Growth::MediumFast, Growth::MediumSlow, Growth::Slow})
        {
            CHECK(Experience::at(growth, 1) == 0);
            CHECK(Experience::at(growth, 0) == 0);
        }
    }

    TEST_CASE("the curves follow the classic formulas, in integer maths")
    {
        CHECK(Experience::at(Growth::Fast, 2) == 6);          // 4*8/5
        CHECK(Experience::at(Growth::Fast, 5) == 100);
        CHECK(Experience::at(Growth::Fast, 100) == 800000);
        CHECK(Experience::at(Growth::MediumFast, 2) == 8);
        CHECK(Experience::at(Growth::MediumFast, 16) == 4096);
        CHECK(Experience::at(Growth::MediumFast, 100) == 1000000);
        CHECK(Experience::at(Growth::MediumSlow, 2) == 9);    // 48/5 - 60 + 200 - 140
        CHECK(Experience::at(Growth::MediumSlow, 5) == 135);
        CHECK(Experience::at(Growth::MediumSlow, 7) == 236);
        CHECK(Experience::at(Growth::MediumSlow, 10) == 560);
        CHECK(Experience::at(Growth::MediumSlow, 16) == 2535);
        CHECK(Experience::at(Growth::MediumSlow, 36) == 40007);
        CHECK(Experience::at(Growth::MediumSlow, 100) == 1059860);
        CHECK(Experience::at(Growth::Slow, 2) == 10);         // 5*8/4
        CHECK(Experience::at(Growth::Slow, 100) == 1250000);
    }

    TEST_CASE("past level 100 the curve stays at level 100")
    {
        CHECK(Experience::at(Growth::MediumSlow, 101) == Experience::at(Growth::MediumSlow, 100));
    }

    TEST_CASE("each curve rises from level to level")
    {
        for (const Growth growth : {Growth::Fast, Growth::MediumFast, Growth::MediumSlow, Growth::Slow})
            for (int level = 1; level < Experience::kMaxLevel; ++level)
            {
                CAPTURE(level);
                CHECK(Experience::at(growth, level) < Experience::at(growth, level + 1));
            }
    }

    TEST_CASE("levelFor is the highest level reached, from 1 to 100")
    {
        CHECK(Experience::levelFor(Growth::MediumSlow, 0) == 1);
        CHECK(Experience::levelFor(Growth::MediumSlow, 8) == 1);
        CHECK(Experience::levelFor(Growth::MediumSlow, 9) == 2);
        CHECK(Experience::levelFor(Growth::MediumSlow, 135) == 5);
        CHECK(Experience::levelFor(Growth::MediumSlow, 235) == 6);
        CHECK(Experience::levelFor(Growth::MediumSlow, 236) == 7);
        CHECK(Experience::levelFor(Growth::MediumSlow, 1059860) == 100);
        CHECK(Experience::levelFor(Growth::MediumSlow, 2000000000) == 100);
        for (int level = 1; level <= 100; ++level)
        {
            CAPTURE(level);
            CHECK(Experience::levelFor(Growth::Fast, Experience::at(Growth::Fast, level)) == level);
        }
    }

    TEST_CASE("a wild creature yields baseExp times level over 7, at least 1")
    {
        CHECK(Experience::yield(64, 5) == 45);  // a level 5 Bulbasaur: 320/7
        CHECK(Experience::yield(62, 3) == 26);  // a level 3 Charmander: 186/7
        CHECK(Experience::yield(240, 100) == 3428);
        CHECK(Experience::yield(1, 1) == 1);    // 1/7 rounds to 0, then the minimum
    }
}

} // namespace pokemon_rpg
