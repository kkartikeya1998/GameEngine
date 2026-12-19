// Tests for CameraShake (pokemon_rpg/state/CameraShake.h, D191): how far the picture is
// off after a hit. What is drawn with it: GameplayRendererTests and BattleHudRendererTests;
// which hits shake it: BattleStateTests.
#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>

#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/state/CameraShake.h"

namespace pokemon_rpg
{
using engine::Vec2f;

namespace
{
    constexpr float kDt = 1.f / 60.f;

    doctest::Approx about(float value) { return doctest::Approx(value).epsilon(0.001); }
}

TEST_SUITE("CameraShake")
{
    TEST_CASE("it is as strong as the share of health lost, between a scratch and half of it")
    {
        const CameraShakeConfig config; // 2 to 10 px, full at 0.5
        const auto strengthOf = [&config](float share)
        {
            CameraShake shake(config);
            shake.hit(share);
            return shake.strength();
        };
        CHECK(strengthOf(0.f) == 0.f);
        CHECK(strengthOf(0.0001f) == about(2.f));
        CHECK(strengthOf(0.25f) == about(6.f));
        CHECK(strengthOf(0.5f) == about(10.f));
        CHECK(strengthOf(1.f) == about(10.f));
    }

    TEST_CASE("it swings to every side in whole pixels, never farther than its strength, and is over after its duration")
    {
        const CameraShakeConfig config;
        CameraShake shake(config);
        CHECK(shake.offset() == Vec2f{});
        shake.hit(1.f);
        Vec2f least;
        Vec2f most;
        for (int i = 0; i < 17; ++i) // 0.3 s is 18 steps
        {
            shake.update(kDt);
            const Vec2f at = shake.offset();
            CHECK(at.x == std::round(at.x));
            CHECK(at.y == std::round(at.y));
            CHECK(std::hypot(at.x, at.y) <= shake.strength() + 1.f); // rounded
            least = {std::min(least.x, at.x), std::min(least.y, at.y)};
            most = {std::max(most.x, at.x), std::max(most.y, at.y)};
        }
        CHECK(least.x < -2.f);
        CHECK(least.y < -2.f);
        CHECK(most.x > 2.f);
        CHECK(most.y > 2.f);
        shake.update(2.f * kDt);
        CHECK(shake.strength() == 0.f);
        CHECK(shake.offset() == Vec2f{});
    }

    TEST_CASE("a new hit starts it again and never makes it weaker")
    {
        const CameraShakeConfig config;
        CameraShake shake(config);
        shake.hit(1.f);
        shake.update(0.15f);
        REQUIRE(shake.strength() == about(5.f));
        shake.hit(0.0001f); // 2 px by itself
        CHECK(shake.strength() == about(5.f));
        shake.update(0.15f);
        CHECK(shake.strength() == about(2.5f)); // the first alone would be over
        shake.hit(0.5f);
        CHECK(shake.strength() == about(10.f));
    }

    TEST_CASE("a strength or a duration of 0 turns it off")
    {
        CameraShakeConfig config;
        SUBCASE("strength") { config.strength = {0.f, 0.f}; }
        SUBCASE("duration") { config.duration = 0.f; }
        CameraShake shake(config);
        shake.hit(1.f);
        CHECK(shake.offset() == Vec2f{});
        shake.update(kDt);
        CHECK(shake.strength() == 0.f);
        CHECK(shake.offset() == Vec2f{});
    }
}

} // namespace pokemon_rpg
