// Tests for Vec2 (engine/math/Vec2.h): arithmetic and conversion.
#include <doctest/doctest.h>

#include "engine/math/Vec2.h"

namespace engine
{
TEST_SUITE("Vec2")
{
    TEST_CASE("a default vector is zero")
    {
        CHECK(Vec2f{} == Vec2f{0.f, 0.f});
        CHECK(Vec2i{} == Vec2i{0, 0});
    }

    TEST_CASE("vectors add, subtract, negate and scale component-wise")
    {
        const Vec2f a{1.f, 2.f};
        const Vec2f b{3.f, -4.f};

        CHECK(a + b == Vec2f{4.f, -2.f});
        CHECK(a - b == Vec2f{-2.f, 6.f});
        CHECK(-a == Vec2f{-1.f, -2.f});
        CHECK(a * 2.f == Vec2f{2.f, 4.f});
        CHECK(2.f * a == Vec2f{2.f, 4.f});

        Vec2f c = a;
        c += b;
        c *= 0.5f;
        CHECK(c == Vec2f{2.f, -1.f});
    }

    TEST_CASE("an explicit conversion casts each component")
    {
        CHECK(Vec2i(Vec2f{1.9f, -2.5f}) == Vec2i{1, -2});
        CHECK(Vec2f(Vec2i{3, 4}) == Vec2f{3.f, 4.f});
    }
}

} // namespace engine
