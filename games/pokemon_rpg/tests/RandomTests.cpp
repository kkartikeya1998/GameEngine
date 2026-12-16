// Tests for Random (pokemon_rpg/core/Random.h), the game's seeded random source (S05).
#include <doctest/doctest.h>

#include <set>
#include <type_traits>
#include <vector>

#include "engine/utility/Random.h"

namespace pokemon_rpg
{
using engine::Random;

namespace
{
    std::vector<int> draws(Random &random, int count)
    {
        std::vector<int> out;
        for (int i = 0; i < count; ++i)
            out.push_back(random.range(0, 1000));
        return out;
    }
}

TEST_SUITE("Random")
{
    TEST_CASE("the same seed gives the same sequence")
    {
        Random a{123};
        Random b{123};
        CHECK(draws(a, 50) == draws(b, 50));
    }

    TEST_CASE("different seeds give different sequences")
    {
        Random a{1};
        Random b{2};
        CHECK(draws(a, 50) != draws(b, 50));
    }

    TEST_CASE("range is inclusive at both ends and stays inside them")
    {
        Random random{9};
        std::set<int> seen;
        for (int i = 0; i < 2000; ++i)
        {
            const int v = random.range(-2, 2);
            CHECK(v >= -2);
            CHECK(v <= 2);
            seen.insert(v);
        }
        CHECK(seen == std::set<int>{-2, -1, 0, 1, 2});
    }

    TEST_CASE("range with hi <= lo returns lo")
    {
        Random random{9};
        CHECK(random.range(4, 4) == 4);
        CHECK(random.range(7, 3) == 7);
    }

    TEST_CASE("chance(1) and below is always true")
    {
        Random random{9};
        for (int i = 0; i < 100; ++i)
        {
            CHECK(random.chance(1));
            CHECK(random.chance(0));
            CHECK(random.chance(-3));
        }
    }

    TEST_CASE("chance(n) is sometimes true and sometimes false, about 1 in n")
    {
        Random random{11};
        int hits = 0;
        constexpr int kTrials = 5000;
        for (int i = 0; i < kTrials; ++i)
            hits += random.chance(5) ? 1 : 0;
        // Expected 1000. The bounds are many standard deviations (~28) wide.
        CHECK(hits > 800);
        CHECK(hits < 1200);
    }

    TEST_CASE("Random is not copyable, so a sequence can't fork by accident")
    {
        CHECK_FALSE(std::is_copy_constructible_v<Random>);
        CHECK_FALSE(std::is_copy_assignable_v<Random>);
    }
}

} // namespace pokemon_rpg
