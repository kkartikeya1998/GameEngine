// Tests for Sweep (engine/physics/Sweep.h): when a moving box meets another, and the box around its way.
#include <doctest/doctest.h>

#include "engine/physics/Sweep.h"

namespace engine
{

TEST_SUITE("Sweep")
{
    TEST_CASE("entry is the fraction of the way at which two boxes first touch")
    {
        const AABB a{0.f, 0.f, 10.f, 10.f};
        CHECK(Sweep::entry(a, {20.f, 0.f}, AABB{20.f, 0.f, 10.f, 10.f}) == doctest::Approx(0.5f));
        CHECK(Sweep::entry(a, {-20.f, 0.f}, AABB{-20.f, 0.f, 10.f, 10.f}) == doctest::Approx(0.5f));
        CHECK_FALSE(Sweep::entry(a, {5.f, 0.f}, AABB{20.f, 0.f, 10.f, 10.f}));   // too short
        CHECK_FALSE(Sweep::entry(a, {20.f, 0.f}, AABB{20.f, 30.f, 10.f, 10.f})); // off the path
        CHECK(Sweep::entry(a, {20.f, 0.f}, AABB{5.f, 5.f, 10.f, 10.f}) == 0.f);  // overlapping already
        CHECK_FALSE(Sweep::entry(a, {20.f, 0.f}, AABB{-30.f, 0.f, 10.f, 10.f})); // behind
    }

    TEST_CASE("a way that ends exactly at the other box meets it at its end")
    {
        const AABB a{0.f, 0.f, 10.f, 10.f};
        CHECK(Sweep::entry(a, {10.f, 0.f}, AABB{20.f, 0.f, 10.f, 10.f}) == 1.f);
        CHECK(Sweep::entry(a, {0.f, -10.f}, AABB{0.f, -20.f, 10.f, 10.f}) == 1.f);
    }

    TEST_CASE("without a way only what overlaps already is met")
    {
        const AABB a{0.f, 0.f, 10.f, 10.f};
        CHECK(Sweep::entry(a, {0.f, 0.f}, AABB{5.f, 5.f, 10.f, 10.f}) == 0.f);
        CHECK_FALSE(Sweep::entry(a, {0.f, 0.f}, AABB{20.f, 0.f, 10.f, 10.f}));
        CHECK_FALSE(Sweep::entry(a, {0.f, 0.f}, AABB{10.f, 0.f, 10.f, 10.f})); // only touching
    }

    TEST_CASE("covering reaches from where the box is to where it goes, whichever way that is")
    {
        const AABB there = Sweep::covering(AABB{10.f, 20.f, 4.f, 6.f}, {5.f, -8.f});
        CHECK(there.x == 10.f);
        CHECK(there.y == 12.f);
        CHECK(there.width == 9.f);
        CHECK(there.height == 14.f);

        const AABB still = Sweep::covering(AABB{10.f, 20.f, 4.f, 6.f}, {0.f, 0.f});
        CHECK(still.x == 10.f);
        CHECK(still.y == 20.f);
        CHECK(still.width == 4.f);
        CHECK(still.height == 6.f);
    }
}

} // namespace engine
