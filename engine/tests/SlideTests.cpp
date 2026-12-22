// Tests for Slide (engine/physics/Slide.h): one step along x and then y, with a function in place of a world.
#include <doctest/doctest.h>

#include <vector>

#include "engine/physics/Slide.h"

namespace engine
{

TEST_SUITE("Slide")
{
    TEST_CASE("with nothing in the way it goes the whole step")
    {
        const Slide::Result step = Slide::move({10.f, 20.f}, {3.f, -4.f}, [](Vec2f, Vec2f) { return true; });
        CHECK(step.at == Vec2f{13.f, 16.f});
        CHECK_FALSE(step.blockedX);
        CHECK_FALSE(step.blockedY);
    }

    TEST_CASE("a blocked axis is dropped and the other goes on")
    {
        const Slide::Result alongY = Slide::move({0.f, 0.f}, {3.f, 4.f}, [](Vec2f, Vec2f to) { return to.x <= 0.f; });
        CHECK(alongY.at == Vec2f{0.f, 4.f});
        CHECK(alongY.blockedX);
        CHECK_FALSE(alongY.blockedY);

        const Slide::Result alongX = Slide::move({0.f, 0.f}, {3.f, 4.f}, [](Vec2f, Vec2f to) { return to.y <= 0.f; });
        CHECK(alongX.at == Vec2f{3.f, 0.f});
        CHECK_FALSE(alongX.blockedX);
        CHECK(alongX.blockedY);
    }

    TEST_CASE("an axis is taken whole or not at all")
    {
        const Slide::Result step = Slide::move({0.f, 0.f}, {3.f, 0.f}, [](Vec2f, Vec2f to) { return to.x <= 2.f; });
        CHECK(step.at == Vec2f{0.f, 0.f});
        CHECK(step.blockedX);
    }

    TEST_CASE("blocked on both axes it stays where it is")
    {
        const Slide::Result step = Slide::move({5.f, 6.f}, {3.f, 4.f}, [](Vec2f, Vec2f) { return false; });
        CHECK(step.at == Vec2f{5.f, 6.f});
        CHECK(step.blockedX);
        CHECK(step.blockedY);
    }

    TEST_CASE("at a corner where either axis is free but not both, x goes")
    {
        const auto outsideCorner = [](Vec2f, Vec2f to) { return to.x <= 0.f || to.y <= 0.f; };
        const Slide::Result step = Slide::move({0.f, 0.f}, {3.f, 4.f}, outsideCorner);
        CHECK(step.at == Vec2f{3.f, 0.f});
        CHECK_FALSE(step.blockedX);
        CHECK(step.blockedY);
    }

    TEST_CASE("it asks for x from the start, then for y from where x ended")
    {
        struct Asked
        {
            Vec2f from;
            Vec2f to;
        };
        std::vector<Asked> asked;
        bool xFree = true;
        const auto isFree = [&](Vec2f from, Vec2f to)
        {
            asked.push_back({from, to});
            return asked.size() > 1 || xFree;
        };

        SUBCASE("x was free")
        {
            Slide::move({1.f, 2.f}, {3.f, 4.f}, isFree);
            REQUIRE(asked.size() == 2);
            CHECK(asked[1].from == Vec2f{4.f, 2.f});
            CHECK(asked[1].to == Vec2f{4.f, 6.f});
        }
        SUBCASE("x was blocked")
        {
            xFree = false;
            Slide::move({1.f, 2.f}, {3.f, 4.f}, isFree);
            REQUIRE(asked.size() == 2);
            CHECK(asked[1].from == Vec2f{1.f, 2.f});
            CHECK(asked[1].to == Vec2f{1.f, 6.f});
        }
        CHECK(asked[0].from == Vec2f{1.f, 2.f});
        CHECK(asked[0].to == Vec2f{4.f, 2.f});
    }

    TEST_CASE("an axis without a way isn't asked for and isn't blocked")
    {
        int asked = 0;
        const auto never = [&asked](Vec2f, Vec2f)
        {
            ++asked;
            return false;
        };
        const Slide::Result still = Slide::move({1.f, 2.f}, {0.f, 0.f}, never);
        CHECK(asked == 0);
        CHECK(still.at == Vec2f{1.f, 2.f});
        CHECK_FALSE(still.blockedX);
        CHECK_FALSE(still.blockedY);

        const Slide::Result down = Slide::move({1.f, 2.f}, {0.f, 4.f}, never);
        CHECK(asked == 1);
        CHECK_FALSE(down.blockedX);
        CHECK(down.blockedY);
    }
}

} // namespace engine
