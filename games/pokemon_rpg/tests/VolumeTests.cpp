// Tests for ZSpan and Volume (pokemon_rpg/world/Volume.h), docs/10_height H01.
#include <doctest/doctest.h>

#include <initializer_list>

#include "pokemon_rpg/world/Volume.h"

namespace pokemon_rpg
{
using engine::AABB;

TEST_SUITE("Volume")
{
    TEST_CASE("spans overlap when each starts below the other's top - touching ones don't")
    {
        CHECK(ZSpan{0.f, 16.f}.overlaps(ZSpan{8.f, 24.f}));
        CHECK(ZSpan{8.f, 24.f}.overlaps(ZSpan{0.f, 16.f}));
        CHECK(ZSpan{0.f, 16.f}.overlaps(ZSpan{4.f, 8.f})); // one inside the other
        CHECK_FALSE(ZSpan{0.f, 16.f}.overlaps(ZSpan{16.f, 32.f}));
        CHECK_FALSE(ZSpan{16.f, 32.f}.overlaps(ZSpan{0.f, 16.f}));
        CHECK_FALSE(ZSpan{0.f, 16.f}.overlaps(ZSpan{20.f, 32.f}));
    }

    TEST_CASE("a default span starts at the ground and reaches every height")
    {
        const ZSpan unbounded;
        CHECK(unbounded.bottom == 0.f);
        CHECK(unbounded.top == kUnbounded);
        CHECK(unbounded.overlaps(ZSpan{0.f, 1.f}));
        CHECK(unbounded.overlaps(ZSpan{10000.f, 10001.f}));
        CHECK(unbounded.overlaps(ZSpan{5.f, kUnbounded}));
        CHECK(ZSpan{5.f, kUnbounded}.overlaps(unbounded));
    }

    TEST_CASE("volumes collide only when both their footprints and their spans overlap")
    {
        const Volume fence{AABB{0.f, 0.f, 32.f, 8.f}, ZSpan{0.f, 16.f}};
        CHECK(fence.intersects(Volume{AABB{16.f, 4.f, 8.f, 8.f}, ZSpan{0.f, kUnbounded}}));
        CHECK(fence.intersects(Volume{AABB{16.f, 4.f, 8.f, 8.f}, ZSpan{10.f, kUnbounded}}));
        CHECK_FALSE(fence.intersects(Volume{AABB{16.f, 4.f, 8.f, 8.f}, ZSpan{16.f, kUnbounded}})); // above it
        CHECK_FALSE(fence.intersects(Volume{AABB{40.f, 4.f, 8.f, 8.f}, ZSpan{0.f, kUnbounded}}));  // beside it
    }

    TEST_CASE("volumes with default spans collide exactly when their footprints do, as boxes did before heights")
    {
        const AABB a{0.f, 0.f, 10.f, 10.f};
        for (const AABB &b : {AABB{5.f, 5.f, 10.f, 10.f}, AABB{10.f, 0.f, 10.f, 10.f}, AABB{20.f, 20.f, 1.f, 1.f},
                              AABB{3.f, 3.f, 0.f, 0.f}})
        {
            CAPTURE(b.x);
            CHECK(Volume{a}.intersects(Volume{b}) == a.intersects(b));
        }
    }
}

} // namespace pokemon_rpg
