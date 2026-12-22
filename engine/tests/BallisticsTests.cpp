// Tests for Ballistics (engine/physics/Ballistics.h): an arc from its height and time, and how high it is on its way.
#include <doctest/doctest.h>

#include <initializer_list>

#include "engine/physics/Ballistics.h"

namespace engine
{

TEST_SUITE("Ballistics")
{
    TEST_CASE("the arc is v0 = 4h/T and g = 8h/T²")
    {
        const Ballistics::Arc arc = Ballistics::arcOf(64.f, 0.5f);
        CHECK(arc.v0 == doctest::Approx(512.f));
        CHECK(arc.gravity == doctest::Approx(2048.f));
    }

    TEST_CASE("heightAt and heightOnWay agree on one arc: up to its height in the middle, and back down")
    {
        const Ballistics::Arc arc = Ballistics::arcOf(64.f, 0.5f);
        CHECK(Ballistics::heightOnWay(64.f, 0.f) == 0.f);
        CHECK(Ballistics::heightOnWay(64.f, 0.5f) == 64.f);
        CHECK(Ballistics::heightOnWay(64.f, 1.f) == 0.f);
        for (const float way : {0.f, 0.125f, 0.25f, 0.5f, 0.75f, 1.f})
        {
            CAPTURE(way);
            CHECK(Ballistics::heightAt(0.f, arc, way * 0.5f) == doctest::Approx(Ballistics::heightOnWay(64.f, way)));
        }
        CHECK(Ballistics::heightAt(10.f, arc, 0.25f) == doctest::Approx(74.f)); // from where it left
    }

    TEST_CASE("fallTime is when a fall from rest is down, half an arc's time from its top, and 0 without gravity")
    {
        const Ballistics::Arc arc = Ballistics::arcOf(64.f, 0.5f);
        const float seconds = Ballistics::fallTime(64.f, arc.gravity);
        CHECK(seconds == doctest::Approx(0.25f));
        CHECK(Ballistics::heightAt(64.f, {0.f, arc.gravity}, seconds) == doctest::Approx(0.f));
        CHECK(Ballistics::fallTime(0.f, arc.gravity) == 0.f);
        CHECK(Ballistics::fallTime(64.f, 0.f) == 0.f);
    }
}

} // namespace engine
