// Tests for VerticalMotion (pokemon_rpg/ecs/movement/VerticalMotion.h): the arc in
// closed form, take-off, landing, falls, the kept press and the recovery (docs/height, H03, D84).
#include <doctest/doctest.h>

#include <algorithm>

#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/ecs/movement/VerticalMotion.h"

namespace pokemon_rpg
{
namespace
{
    constexpr float kHeight = 64.f;  // world px
    constexpr float kAirTime = 0.5f; // s
    // Times that are exact in binary, so the timers reach exactly 0.
    const VerticalMotion::Jump kJump{VerticalMotion::arcOf(kHeight, kAirTime), 0.125f, 0.25f};

    ElevationComponent jumped()
    {
        ElevationComponent elevation;
        REQUIRE(VerticalMotion::takeOff(elevation, kJump, true));
        return elevation;
    }
}

TEST_SUITE("VerticalMotion")
{
    TEST_CASE("the arc is v0 = 4h/T and g = 8h/T², and jumpOf turns tiles into world px")
    {
        const VerticalMotion::Arc arc = VerticalMotion::arcOf(64.f, 0.5f);
        CHECK(arc.v0 == doctest::Approx(512.f));
        CHECK(arc.gravity == doctest::Approx(2048.f));

        JumpConfig config; // 0.5 tile, 0.55 s, buffer 0.1, recovery 0.15
        const VerticalMotion::Jump jump = VerticalMotion::jumpOf(config, 128.f);
        CHECK(jump.arc.v0 == doctest::Approx(4.f * 64.f / 0.55f));
        CHECK(jump.arc.gravity == doctest::Approx(8.f * 64.f / (0.55f * 0.55f)));
        CHECK(jump.buffer == config.buffer);
        CHECK(jump.recovery == config.recovery);
    }

    TEST_CASE("progress is 0 at the take-off, 0.5 at the apex and 1 back at its height; a fall starts at 0.5")
    {
        const VerticalMotion::Arc &arc = kJump.arc; // lands at kAirTime
        CHECK(VerticalMotion::progress(Airborne{0.f, arc.v0, 0.f}, arc) == 0.f);
        CHECK(VerticalMotion::progress(Airborne{0.f, arc.v0, kAirTime / 4.f}, arc) == doctest::Approx(0.25f));
        CHECK(VerticalMotion::progress(Airborne{0.f, arc.v0, kAirTime / 2.f}, arc) == doctest::Approx(0.5f));
        CHECK(VerticalMotion::progress(Airborne{0.f, arc.v0, kAirTime}, arc) == doctest::Approx(1.f));
        CHECK(VerticalMotion::progress(Airborne{0.f, arc.v0, 2.f * kAirTime}, arc) == doctest::Approx(2.f)); // not clamped
        CHECK(VerticalMotion::progress(Airborne{40.f, 0.f, 0.f}, arc) == doctest::Approx(0.5f)); // off a top
        CHECK(VerticalMotion::progress(Airborne{40.f, 0.f, kAirTime / 2.f}, arc) == doctest::Approx(1.f));
        CHECK(VerticalMotion::progress(Airborne{0.f, 0.f, 1.f}, VerticalMotion::Arc{}) == 0.5f); // no arc
    }

    TEST_CASE("a take-off from the ground reaches exactly the height at T/2 and lands at T, into recovery")
    {
        ElevationComponent elevation = jumped();
        CHECK(elevation.airborne());
        CHECK(elevation.jumpBuffer == 0.f); // the press is used up

        VerticalMotion::step(elevation, kJump, Floor{}, kAirTime / 2.f);
        CHECK(elevation.z == doctest::Approx(kHeight));
        CHECK(VerticalMotion::verticalSpeed(std::get<Airborne>(elevation.mode), kJump.arc) ==
              doctest::Approx(0.f).epsilon(1e-4));
        CHECK(elevation.airborne());

        VerticalMotion::step(elevation, kJump, Floor{}, kAirTime / 2.f);
        CHECK(elevation.grounded());
        CHECK(elevation.z == 0.f);
        CHECK(elevation.recovery == kJump.recovery);
    }

    TEST_CASE("in small steps z never goes below the floor, and the landing comes within a step of T")
    {
        const Floor floor{20.f, 100.f};
        ElevationComponent elevation;
        elevation.z = 20.f;
        REQUIRE(VerticalMotion::takeOff(elevation, kJump, true));
        constexpr float dt = 1.f / 60.f;
        int steps = 0;
        float highest = 0.f;
        while (!elevation.grounded() && steps < 100)
        {
            VerticalMotion::step(elevation, kJump, floor, dt);
            CHECK(elevation.z >= floor.z);
            highest = std::max(highest, elevation.z);
            ++steps;
        }
        CHECK(elevation.grounded());
        CHECK(elevation.z == 20.f);
        CHECK(static_cast<float>(steps) * dt == doctest::Approx(kAirTime).epsilon(dt / kAirTime + 1e-3));
        CHECK(highest <= 20.f + kHeight + 1e-3f);
        CHECK(highest > 20.f + kHeight - 1.f);
        CHECK(elevation.floor.depth == 100.f); // the floor of the last step is kept
    }

    TEST_CASE("coming down over a higher floor lands on it")
    {
        ElevationComponent elevation = jumped();
        VerticalMotion::step(elevation, kJump, Floor{}, kAirTime / 2.f); // at the apex, 64
        VerticalMotion::step(elevation, kJump, Floor{30.f, 5.f}, kAirTime / 4.f); // at 48
        CHECK(elevation.airborne());
        CHECK(elevation.z == doctest::Approx(48.f));
        VerticalMotion::step(elevation, kJump, Floor{30.f, 5.f}, kAirTime / 4.f); // would be at 0
        CHECK(elevation.grounded());
        CHECK(elevation.z == 30.f);
        CHECK(elevation.floor.z == 30.f);
    }

    TEST_CASE("a grounded entity whose floor drops away falls from rest and lands on the new floor")
    {
        ElevationComponent elevation;
        elevation.z = 16.f; // on a top that is gone from under it
        VerticalMotion::step(elevation, kJump, Floor{}, 0.05f);
        REQUIRE(elevation.airborne());
        CHECK(std::get<Airborne>(elevation.mode).v0 == 0.f);
        CHECK(std::get<Airborne>(elevation.mode).z0 == 16.f);
        CHECK(elevation.z == doctest::Approx(16.f - 0.5f * kJump.arc.gravity * 0.05f * 0.05f));

        VerticalMotion::step(elevation, kJump, Floor{}, 0.5f);
        CHECK(elevation.grounded());
        CHECK(elevation.z == 0.f);
        CHECK(elevation.recovery == kJump.recovery);
    }

    TEST_CASE("a grounded entity stays on its floor")
    {
        ElevationComponent elevation;
        elevation.z = 16.f;
        VerticalMotion::step(elevation, kJump, Floor{16.f, 3.f}, 0.1f);
        CHECK(elevation.grounded());
        CHECK(elevation.z == 16.f);
    }

    TEST_CASE("no take-off in the air or in recovery; a press there is kept, and waits out the recovery")
    {
        ElevationComponent elevation = jumped();
        VerticalMotion::step(elevation, kJump, Floor{}, kAirTime - 0.0625f);
        CHECK_FALSE(VerticalMotion::takeOff(elevation, kJump, true)); // in the air, 0.0625 s before the landing: kept
        CHECK(elevation.jumpBuffer == kJump.buffer);
        VerticalMotion::step(elevation, kJump, Floor{}, 0.0625f);
        REQUIRE(elevation.grounded());
        CHECK(elevation.jumpBuffer == 0.0625f); // it runs down in the air only

        CHECK_FALSE(VerticalMotion::takeOff(elevation, kJump, false)); // in recovery: it waits
        VerticalMotion::step(elevation, kJump, Floor{}, 0.125f);
        CHECK_FALSE(VerticalMotion::takeOff(elevation, kJump, false)); // 0.125 s of recovery left
        CHECK(elevation.jumpBuffer == 0.0625f);
        VerticalMotion::step(elevation, kJump, Floor{}, 0.125f);
        CHECK(elevation.recovery == 0.f);
        CHECK(VerticalMotion::takeOff(elevation, kJump, false)); // the kept press jumps
        CHECK(elevation.airborne());
        CHECK(elevation.jumpBuffer == 0.f);
    }

    TEST_CASE("a press in recovery jumps when it ends")
    {
        ElevationComponent elevation;
        elevation.recovery = 0.125f;
        CHECK_FALSE(VerticalMotion::takeOff(elevation, kJump, true));
        VerticalMotion::step(elevation, kJump, Floor{}, 0.125f);
        CHECK(VerticalMotion::takeOff(elevation, kJump, false));
    }

    TEST_CASE("a press in the air more than buffer s before the landing is forgotten")
    {
        ElevationComponent elevation = jumped();
        CHECK_FALSE(VerticalMotion::takeOff(elevation, kJump, true));
        VerticalMotion::step(elevation, kJump, Floor{}, 0.25f);
        CHECK(elevation.jumpBuffer == 0.f);
        VerticalMotion::step(elevation, kJump, Floor{}, kAirTime);
        REQUIRE(elevation.grounded());
        VerticalMotion::step(elevation, kJump, Floor{}, kJump.recovery);
        CHECK_FALSE(VerticalMotion::takeOff(elevation, kJump, false));
        CHECK(elevation.grounded());
    }

    TEST_CASE("a take-off starts from the floor it stands on")
    {
        ElevationComponent elevation;
        elevation.z = 16.f;
        REQUIRE(VerticalMotion::takeOff(elevation, kJump, true));
        CHECK(std::get<Airborne>(elevation.mode).z0 == 16.f);
        CHECK(std::get<Airborne>(elevation.mode).v0 == kJump.arc.v0);
    }

    TEST_CASE("Flying is left alone")
    {
        ElevationComponent elevation;
        elevation.z = 50.f;
        elevation.mode = Flying{};
        VerticalMotion::step(elevation, kJump, Floor{}, 1.f);
        CHECK(elevation.z == 50.f);
        CHECK(std::holds_alternative<Flying>(elevation.mode));
        CHECK_FALSE(VerticalMotion::takeOff(elevation, kJump, true));
    }
}

} // namespace pokemon_rpg
