// Tests for ThrownBallSystem (pokemon_rpg/ecs/capture/ThrownBallSystem.h, wild_pokemon
// WP08): the arc of a thrown ball, what stops it, how it falls and bounces, and
// where it lies, against a fake INavigationQuery. Tiles of 100 px.
#include <doctest/doctest.h>

#include <algorithm>
#include <optional>
#include <vector>

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/math/AABB.h"
#include "engine/math/Rect.h"
#include "engine/physics/SpatialIndex.h"
#include "engine/physics/Volume.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/ecs/capture/ThrownBallComponent.h"
#include "pokemon_rpg/ecs/capture/ThrownBallSystem.h"
#include "pokemon_rpg/ecs/lifetime/LifetimeComponent.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"
#include "pokemon_rpg/world/INavigationQuery.h"

namespace pokemon_rpg
{
using engine::AABB;
using engine::CollisionComponent;
using engine::EntityID;
using engine::FloatRect;
using engine::PositionComponent;
using engine::Registry;
using engine::SpatialIndex;
using engine::Vec2f;
using engine::Volume;
using engine::kUnbounded;

namespace
{
    constexpr float kTile = 100.f;
    constexpr float kDt = 1.f / 60.f;

    // Open ground of 2000 x 2000 px, but for what a test sets.
    struct FakeNavigation final : INavigationQuery
    {
        std::optional<AABB> wall;
        std::optional<AABB> water;
        bool nowhere = false; // nobody can stand anywhere

        bool inBounds(const AABB &box) const override
        {
            return box.x >= 0.f && box.y >= 0.f && box.x + box.width <= 2000.f && box.y + box.height <= 2000.f;
        }
        bool isPassable(const AABB &box, Traversal traversal) const override
        {
            return inBounds(box) && !(wall && wall->intersects(box)) &&
                   !(water && water->intersects(box) && !any(traversal & Traversal::Flying));
        }
        bool isBlocked(const Volume &, EntityID) const override { return nowhere; }
        Floor floorUnder(const Volume &, EntityID) const override { return {}; }
    };

    // The thrower is 20 x 20 px and 40 high, its middle at (500, 490).
    struct Fixture
    {
        Registry registry;
        SpatialIndex spatial;
        FakeNavigation navigation;
        FloatRect limits{{0.f, 0.f}, {2000.f, 2000.f}};
        CaptureConfig config{"ball", 4.f, 8.f, 0.25f, 2.f};
        DropBounceConfig bounce{0.4f, 0.4f, 2, 0.6f};
        EntityID thrower = pokemon(500.f);
        std::vector<ThrownBallSystem::Hit> hits; // of all steps
        float highest = 0.f;       // of the flight, by run()
        float highestBounce = 0.f; // after it touched the ground

        Fixture() { spatial.reset(20, 20, kTile); }

        // Its box is 20 x 20 px with its bottom centre at (x, 500).
        EntityID box(float x, float height)
        {
            const EntityID id = registry.create();
            registry.add<PositionComponent>(id, x, 500.f);
            auto &collision = registry.add<CollisionComponent>(id, 0.f, 0.f, 20.f, 20.f);
            collision.sizeZ = height;
            return id;
        }

        EntityID prop(float x, float height)
        {
            const EntityID id = box(x, height);
            spatial.insert(id, registry.get<CollisionComponent>(id)->resolve(x, 500.f));
            return id;
        }

        EntityID pokemon(float x, float z = 0.f)
        {
            const EntityID id = box(x, 40.f);
            registry.add<ElevationComponent>(id).z = z;
            return id;
        }

        ThrownBallComponent launch(Vec2f aim) const
        {
            return ThrownBallSystem::launch(registry, thrower, aim, config, kTile);
        }

        EntityID throwAt(Vec2f aim)
        {
            const ThrownBallComponent ball = launch(aim);
            const EntityID id = registry.create();
            registry.add<PositionComponent>(id, ball.from.x, ball.from.y);
            registry.add<CollisionComponent>(id, 0.f, 0.f, 20.f, 20.f, false);
            registry.add<ThrownBallComponent>(id, ball);
            return id;
        }

        void step()
        {
            for (const ThrownBallSystem::Hit &hit :
                 ThrownBallSystem::update(registry, navigation, spatial, limits, bounce, kTile, kDt))
                hits.push_back(hit);
        }

        const ThrownBallComponent *ball(EntityID id) const { return registry.get<ThrownBallComponent>(id); }

        Vec2f at(EntityID id) const
        {
            const auto &pos = *registry.get<PositionComponent>(id);
            return {pos.x, pos.y};
        }

        // Until its flight is over; where that was.
        Vec2f flown(EntityID id)
        {
            for (int i = 0; i < 300 && ball(id) && ball(id)->phase == BallPhase::Flying; ++i)
            {
                step();
                highest = std::max(highest, ball(id)->z);
            }
            REQUIRE(ball(id) != nullptr);
            REQUIRE(ball(id)->phase == BallPhase::Falling);
            return ball(id)->from;
        }

        // Until it lies still; where that is.
        Vec2f lies(EntityID id)
        {
            (void)flown(id);
            for (int i = 0; i < 300 && ball(id); ++i)
            {
                if (ball(id)->age > ball(id)->drop)
                    highestBounce = std::max(highestBounce, ball(id)->z);
                step();
            }
            REQUIRE(ball(id) == nullptr);
            return at(id);
        }
    };
}

TEST_SUITE("ThrownBallSystem")
{
    TEST_CASE("a throw goes from the thrower's middle to the aim, the farther the longer and the higher")
    {
        Fixture f;
        const ThrownBallComponent close = f.launch({700.f, 490.f});
        CHECK(close.from == Vec2f{500.f, 490.f});
        CHECK(close.to == Vec2f{700.f, 490.f});
        CHECK(close.fromZ == doctest::Approx(10.f)); // the ball's bottom: its middle is at 20
        CHECK(close.toZ == 0.f);
        CHECK(close.rise == doctest::Approx(50.f));
        CHECK(close.seconds == doctest::Approx(0.25f));
        CHECK(close.spin == doctest::Approx(720.f));

        const ThrownBallComponent left = f.launch({100.f, 490.f});
        CHECK(left.rise == doctest::Approx(100.f));
        CHECK(left.seconds == doctest::Approx(0.5f));
        CHECK(left.spin == doctest::Approx(-720.f)); // it turns the way it flies

        const ThrownBallComponent cut = f.launch({1500.f, 490.f}); // beyond the 4 tiles
        CHECK(cut.to.x == doctest::Approx(900.f));
        CHECK(cut.seconds == doctest::Approx(0.5f));
    }

    TEST_CASE("one that hits nothing lands at the aim, bounces there and lies still, an item like any other")
    {
        Fixture f;
        const EntityID ball = f.throwAt({700.f, 490.f});
        CHECK(f.lies(ball) == Vec2f{700.f, 490.f});
        CHECK(f.highest == doctest::Approx(55.f).epsilon(0.03)); // half of 10, and the 50 of the arc
        CHECK(f.highestBounce == doctest::Approx(14.4f).epsilon(0.03)); // the second arc of a drop: 40 x 0.6^2
    }

    TEST_CASE("an aim on a Pokemon's picture means the Pokemon, on the ground or in the air")
    {
        Fixture f;
        (void)f.pokemon(650.f);
        const ThrownBallComponent ground = f.launch({655.f, 455.f}); // its head: behind it on the ground
        CHECK(ground.to == Vec2f{650.f, 490.f});
        CHECK(ground.toZ == doctest::Approx(10.f));
        CHECK(f.launch({650.f, 400.f}).to == Vec2f{650.f, 400.f}); // above its head

        (void)f.pokemon(350.f, 60.f);
        const ThrownBallComponent air = f.launch({350.f, 410.f});
        CHECK(air.to == Vec2f{350.f, 490.f});
        CHECK(air.toZ == doctest::Approx(70.f));
        CHECK(f.launch({350.f, 495.f}).toZ == 0.f); // the ground under it
    }

    TEST_CASE("it falls off the first Pokemon it touches, and bounces on the ground too")
    {
        Fixture f;
        const EntityID target = f.pokemon(650.f);
        const EntityID ball = f.throwAt({650.f, 480.f});
        const Vec2f hit = f.flown(ball);
        REQUIRE(f.hits.size() == 1); // told once
        CHECK(f.hits[0].ball == ball);
        CHECK(f.hits[0].target == target);
        CHECK(hit.x == doctest::Approx(630.f)); // edge to edge: the ball is 20 wide
        CHECK(f.ball(ball)->fromZ > 0.f);
        CHECK(f.ball(ball)->drop > 0.f);
        CHECK(f.lies(ball).x == doctest::Approx(630.f));
        CHECK(f.highestBounce == doctest::Approx(14.4f).epsilon(0.03));
    }

    TEST_CASE("a Pokemon behind a tree isn't hit")
    {
        Fixture f;
        (void)f.prop(600.f, kUnbounded);
        (void)f.pokemon(650.f);
        CHECK(f.flown(f.throwAt({650.f, 480.f})).x == doctest::Approx(590.f).epsilon(0.001));
        CHECK(f.hits.empty());
    }

    TEST_CASE("a ball that is held hangs in the air before it falls, and one that caught somebody is gone soon after")
    {
        Fixture f;
        (void)f.pokemon(650.f);
        const EntityID ball = f.throwAt({650.f, 480.f});
        (void)f.flown(ball);
        ThrownBallComponent &held = *f.registry.get<ThrownBallComponent>(ball);
        held.hold = 0.5f;
        held.caught = true;
        const float z = held.z;
        REQUIRE(z > 0.f);
        for (int i = 0; i < 29; ++i)
            f.step();
        CHECK(f.ball(ball)->z == z);
        for (int i = 0; i < 4; ++i)
            f.step();
        CHECK(f.ball(ball)->z < z);
        CHECK_FALSE(f.registry.has<LifetimeComponent>(ball));
        (void)f.lies(ball);
        CHECK(f.highestBounce == doctest::Approx(14.4f).epsilon(0.03)); // as any other
        REQUIRE(f.registry.has<LifetimeComponent>(ball));
        CHECK(f.registry.get<LifetimeComponent>(ball)->remainingSeconds == ThrownBallSystem::kCaughtRest);
    }

    TEST_CASE("one in the air is hit there, and one on the ground is flown over")
    {
        Fixture f;
        (void)f.pokemon(650.f);
        CHECK(f.lies(f.throwAt({900.f, 490.f})).x == doctest::Approx(900.f)); // 100 px up over the 40 of its body

        (void)f.pokemon(350.f, 60.f);
        CHECK(f.flown(f.throwAt({350.f, 410.f})).x == doctest::Approx(370.f));
    }

    TEST_CASE("a solid thing stops it only as high as it flies")
    {
        Fixture f;
        SUBCASE("a tall one")
        {
            (void)f.prop(600.f, kUnbounded);
            CHECK(f.flown(f.throwAt({700.f, 490.f})).x == doctest::Approx(590.f).epsilon(0.001));
            CHECK(f.hits.empty()); // no Pokemon
        }
        SUBCASE("a low one")
        {
            (void)f.prop(600.f, 10.f);
            CHECK(f.flown(f.throwAt({700.f, 490.f})).x == doctest::Approx(700.f));
        }
    }

    TEST_CASE("a wall and the edge of the limits stop it, and it lies where one can stand")
    {
        Fixture f;
        SUBCASE("a wall")
        {
            f.navigation.wall = AABB{600.f, 0.f, 100.f, 2000.f};
            const EntityID ball = f.throwAt({700.f, 490.f});
            const float x = f.flown(ball).x;
            CHECK(x <= 600.f);
            CHECK(x > 595.f);
            CHECK(f.lies(ball).x <= 590.f); // its box is 20 wide
        }
        SUBCASE("the edge of a battle's field")
        {
            f.limits = FloatRect{{0.f, 0.f}, {560.f, 2000.f}};
            const float x = f.flown(f.throwAt({700.f, 490.f})).x;
            CHECK(x <= 560.f);
            CHECK(x > 545.f);
        }
    }

    TEST_CASE("one that lands where nobody can walk rolls to the nearest place where one can")
    {
        Fixture f;
        f.navigation.water = AABB{600.f, 0.f, 1400.f, 2000.f};
        SUBCASE("near the shore")
        {
            const EntityID ball = f.throwAt({700.f, 490.f});
            CHECK(f.flown(ball).x == doctest::Approx(700.f)); // water doesn't stop it
            CHECK(f.lies(ball) == Vec2f{590.f, 490.f});
        }
        SUBCASE("far out: it is looked for on the way back")
        {
            const EntityID ball = f.throwAt({900.f, 490.f});
            CHECK(f.flown(ball).x == doctest::Approx(900.f));
            CHECK(f.lies(ball).x == doctest::Approx(590.f).epsilon(0.002));
        }
        SUBCASE("without any place it comes back to where it was thrown")
        {
            f.navigation.nowhere = true;
            CHECK(f.lies(f.throwAt({700.f, 490.f})) == Vec2f{500.f, 490.f});
        }
    }

    TEST_CASE("a throw at one's own feet, and one without bounces, end too")
    {
        Fixture f;
        CHECK(f.lies(f.throwAt({500.f, 490.f})) == Vec2f{500.f, 490.f});
        f.bounce = DropBounceConfig{0.f, 0.f, 0, 1.f};
        CHECK(f.lies(f.throwAt({700.f, 490.f})) == Vec2f{700.f, 490.f});
    }
}

} // namespace pokemon_rpg
