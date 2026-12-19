// Tests for HitShape (pokemon_rpg/ecs/battle/HitShape.h): an ellipse, a triangle and a turned box against a box.
#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

#include "pokemon_rpg/ecs/battle/HitShape.h"

namespace pokemon_rpg
{
using engine::AABB;
using engine::Vec2f;

TEST_SUITE("HitShape")
{
    TEST_CASE("an ellipse overlaps a box whose nearest point is in it, not one that only its bounding box reaches")
    {
        const Vec2f centre{100.f, 100.f};
        const Vec2f radii{50.f, 20.f};
        const auto overlaps = [&](const AABB &box) { return HitShape::ellipseOverlaps(centre, radii, box); };
        CHECK(overlaps({95.f, 95.f, 10.f, 10.f}));   // in the middle
        CHECK(overlaps({0.f, 0.f, 300.f, 300.f}));   // around it
        CHECK(overlaps({149.f, 95.f, 10.f, 10.f}));  // its right end
        CHECK_FALSE(overlaps({150.f, 95.f, 10.f, 10.f})); // touching
        CHECK(overlaps({95.f, 119.f, 10.f, 10.f}));  // its lower end
        CHECK_FALSE(overlaps({95.f, 120.f, 10.f, 10.f}));
        CHECK_FALSE(overlaps({140.f, 115.f, 10.f, 10.f})); // in the corner of its bounding box
        CHECK_FALSE(HitShape::ellipseOverlaps(centre, {0.f, 0.f}, {95.f, 95.f, 10.f, 10.f}));
    }

    TEST_CASE("a triangle overlaps a box in either order of its corners, not one beside its slanting side")
    {
        const Vec2f tip{0.f, 0.f};
        const Vec2f low{100.f, 25.f};
        const Vec2f high{100.f, -25.f};
        for (const HitShape::Triangle &jet : {HitShape::Triangle{tip, low, high}, HitShape::Triangle{tip, high, low}})
        {
            CHECK(HitShape::convexOverlaps(jet, {50.f, -2.f, 4.f, 4.f}));        // in it
            CHECK(HitShape::convexOverlaps(jet, {-10.f, -50.f, 200.f, 100.f}));  // around it
            CHECK(HitShape::convexOverlaps(jet, {80.f, 18.f, 10.f, 10.f}));      // over its side
            CHECK_FALSE(HitShape::convexOverlaps(jet, {10.f, 10.f, 10.f, 10.f})); // beside it
            CHECK_FALSE(HitShape::convexOverlaps(jet, {100.f, -5.f, 10.f, 10.f})); // touching its front
            CHECK_FALSE(HitShape::convexOverlaps(jet, {-10.f, -5.f, 10.f, 10.f})); // behind it
        }
    }

    TEST_CASE("boxTowards begins at the middle of its near side and is turned to its way")
    {
        CHECK(HitShape::boxTowards({10.f, 20.f}, {1.f, 0.f}, 30.f, 8.f) ==
              HitShape::Quad{Vec2f{10.f, 16.f}, {40.f, 16.f}, {40.f, 24.f}, {10.f, 24.f}});
        CHECK(HitShape::boxTowards({10.f, 20.f}, {0.f, -1.f}, 30.f, 8.f) ==
              HitShape::Quad{Vec2f{6.f, 20.f}, {6.f, -10.f}, {14.f, -10.f}, {14.f, 20.f}});
    }

    TEST_CASE("a turned box overlaps what is in it, not what only its bounding box reaches")
    {
        constexpr float d = 0.70710678f;
        const HitShape::Quad front = HitShape::boxTowards({0.f, 0.f}, {d, d}, 20.f, 100.f); // from (35, -35) to (-35, 35)
        const auto overlaps = [&](const AABB &box) { return HitShape::convexOverlaps(front, box); };
        CHECK(overlaps({5.f, 5.f, 4.f, 4.f}));          // in it
        CHECK(overlaps({-100.f, -100.f, 200.f, 200.f})); // around it
        CHECK(overlaps({36.f, -22.f, 4.f, 4.f}));        // near one end
        CHECK_FALSE(overlaps({25.f, 25.f, 4.f, 4.f}));   // in front of it, within the bounding box
        CHECK_FALSE(overlaps({-30.f, -30.f, 20.f, 20.f})); // behind it
        CHECK_FALSE(overlaps({60.f, -60.f, 10.f, 10.f})); // beyond its end
    }

    TEST_CASE("a box without a direction is a point")
    {
        const HitShape::Quad point = HitShape::boxTowards({10.f, 10.f}, {0.f, 0.f}, 20.f, 100.f);
        CHECK(HitShape::convexOverlaps(point, {5.f, 5.f, 10.f, 10.f}));
        CHECK_FALSE(HitShape::convexOverlaps(point, {15.f, 5.f, 10.f, 10.f}));
    }

    TEST_CASE("the points of an edge lie on it, close together")
    {
        const std::vector<Vec2f> ring = HitShape::ellipseEdge({10.f, 20.f}, {50.f, 20.f}, 4.f);
        for (std::size_t i = 0; i < ring.size(); ++i)
        {
            const Vec2f p = ring[i];
            const Vec2f next = ring[(i + 1) % ring.size()];
            CHECK(std::hypot((p.x - 10.f) / 50.f, (p.y - 20.f) / 20.f) == doctest::Approx(1.f));
            CHECK(std::hypot(next.x - p.x, next.y - p.y) < 4.01f);
        }
        const std::vector<Vec2f> jet =
            HitShape::convexEdge(HitShape::Triangle{Vec2f{0.f, 0.f}, {30.f, 10.f}, {30.f, -10.f}}, 4.f);
        for (const Vec2f corner : {Vec2f{0.f, 0.f}, Vec2f{30.f, 10.f}, Vec2f{30.f, -10.f}})
            CHECK(std::ranges::find(jet, corner) != jet.end());
        for (std::size_t i = 0; i < jet.size(); ++i)
        {
            const Vec2f next = jet[(i + 1) % jet.size()];
            CHECK(std::hypot(next.x - jet[i].x, next.y - jet[i].y) < 4.01f);
        }
    }
}

} // namespace pokemon_rpg
