// Tests for Random (engine/utility/Random.h), the seeded random source both
// games share (restructure R11). The RPG's tests of range and chance stay in
// pokemon_rpg_tests (RandomTests.cpp there); these check the merged API.
#include <doctest/doctest.h>

#include <random>
#include <type_traits>
#include <vector>

#include "engine/utility/Random.h"

namespace engine
{
TEST_SUITE("Random")
{
    TEST_CASE("range, chance and uniform draw what std::mt19937 and the standard distributions give")
    {
        Random random{42};
        std::mt19937 reference{42};
        for (int i = 0; i < 20; ++i)
        {
            CHECK(random.range(0, 1000) == std::uniform_int_distribution<int>(0, 1000)(reference));
            CHECK(random.chance(4) == (std::uniform_int_distribution<int>(0, 3)(reference) == 0));
            CHECK(random.uniform(-1.f, 3.f) == std::uniform_real_distribution<float>(-1.f, 3.f)(reference));
        }
    }

    TEST_CASE("uniform stays between lo and hi")
    {
        Random random{5};
        for (int i = 0; i < 2000; ++i)
        {
            const float v = random.uniform(10.f, 12.f);
            CHECK(v >= 10.f);
            CHECK(v <= 12.f); // hi itself is possible by rounding (LWG 2524)
        }
    }

    TEST_CASE("uniform with hi <= lo returns lo and draws nothing")
    {
        Random random{5};
        Random untouched{5};
        CHECK(random.uniform(2.f, 2.f) == 2.f);
        CHECK(random.uniform(3.f, 1.f) == 3.f);
        CHECK(random.range(0, 1000) == untouched.range(0, 1000));
    }

    TEST_CASE("the same seed gives the same mixed sequence")
    {
        const auto draws = [](Random &random)
        {
            std::vector<float> out;
            for (int i = 0; i < 30; ++i)
            {
                out.push_back(static_cast<float>(random.range(0, 9)));
                out.push_back(random.uniform(0.f, 1.f));
                out.push_back(random.chance(3) ? 1.f : 0.f);
            }
            return out;
        };
        Random a{77};
        Random b{77};
        CHECK(draws(a) == draws(b));
    }

    TEST_CASE("Random is not copyable")
    {
        CHECK_FALSE(std::is_copy_constructible_v<Random>);
        CHECK_FALSE(std::is_copy_assignable_v<Random>);
    }
}

} // namespace engine
