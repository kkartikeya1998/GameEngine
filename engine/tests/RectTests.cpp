// Tests for Rect (engine/math/Rect.h): half-open contains, interior overlap.
#include <doctest/doctest.h>

#include "engine/math/Rect.h"

namespace engine
{
TEST_SUITE("Rect")
{
    TEST_CASE("contains includes the top-left edge and excludes the bottom-right edge")
    {
        const IntRect rect{{10, 20}, {5, 5}};

        CHECK(rect.contains({10, 20}));
        CHECK(rect.contains({14, 24}));
        CHECK_FALSE(rect.contains({15, 20}));
        CHECK_FALSE(rect.contains({10, 25}));
        CHECK_FALSE(rect.contains({9, 22}));
    }

    TEST_CASE("intersects needs overlapping interiors")
    {
        const FloatRect rect{{0.f, 0.f}, {10.f, 10.f}};

        CHECK(rect.intersects(FloatRect{{5.f, 5.f}, {10.f, 10.f}}));
        CHECK(rect.intersects(FloatRect{{2.f, 2.f}, {1.f, 1.f}})); // inside
        CHECK_FALSE(rect.intersects(FloatRect{{10.f, 0.f}, {5.f, 5.f}})); // touching edge
        CHECK_FALSE(rect.intersects(FloatRect{{20.f, 20.f}, {1.f, 1.f}}));
    }

    TEST_CASE("an empty or negative size contains and intersects nothing")
    {
        const IntRect empty{{0, 0}, {0, 0}};
        const IntRect negative{{5, 5}, {-2, -2}};
        const IntRect big{{-100, -100}, {200, 200}};

        CHECK_FALSE(empty.contains({0, 0}));
        CHECK_FALSE(empty.intersects(big));
        CHECK_FALSE(negative.contains({4, 4}));
        CHECK_FALSE(negative.intersects(big));
    }

    TEST_CASE("rects compare by position and size")
    {
        CHECK(IntRect{{1, 2}, {3, 4}} == IntRect{{1, 2}, {3, 4}});
        CHECK_FALSE(IntRect{{1, 2}, {3, 4}} == IntRect{{1, 2}, {3, 5}});
    }
}

} // namespace engine
