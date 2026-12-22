// Tests for BurstSystem (pokemon_rpg/ecs/battle/BurstSystem.h): where a burst goes off
// and whom it hits. Its ellipse reaches 100 px to the sides and 40 up and down, 20 high;
// the user stands at (400, 400).
#include <doctest/doctest.h>

#include <vector>

#include "MoveAreaFixture.h"
#include "engine/math/Rect.h"
#include "pokemon_rpg/ecs/battle/BurstComponent.h"
#include "pokemon_rpg/ecs/battle/BurstSystem.h"

namespace pokemon_rpg
{
using engine::EntityID;
using engine::FloatRect;
using engine::PositionComponent;
using engine::Vec2f;
using engine::kUnbounded;

namespace
{
    struct Fixture : MoveAreaFixture
    {
        FloatRect limits{{0.f, 0.f}, {1280.f, 1280.f}};

        BurstState burst(float range = 0.f) const
        {
            BurstState state;
            state.range = range;
            state.shape = BurstShape{{100.f, 40.f}, 20.f, 0.f, 0.f};
            return state;
        }
        void step(int steps = 1)
        {
            for (int i = 0; i < steps; ++i)
                BurstSystem::update(registry, navigation, spatial, limits, hits, kDt);
        }
        std::vector<EntityID> running() { return registry.collect<BurstComponent>(); }
        // Where the only one went off.
        Vec2f wentOff()
        {
            const std::vector<EntityID> marks = registry.collect<BurstStartComponent>();
            REQUIRE(marks.size() == 1);
            return at(marks[0]);
        }
    };
}

TEST_SUITE("Burst")
{
    TEST_CASE("without a range it goes off around its user, who is then free, and hits every opponent in its ellipse")
    {
        Fixture f;
        const EntityID right = f.fighter({500.f, 400.f});
        const EntityID left = f.fighter({300.f, 400.f});
        const EntityID below = f.fighter({400.f, 435.f});
        const EntityID corner = f.fighter({480.f, 435.f}); // in the bounding box only
        const EntityID friendly = f.fighter({440.f, 400.f}, BattleSide::Player);
        BurstState state = f.burst();
        state.aim = Vec2f{900.f, 400.f};
        state.windup = 2.5f * Fixture::kDt;
        f.start(state);
        f.step(2);
        CHECK(f.hits.empty());
        CHECK(ActorAction::isWindingUp(&f.action(f.user)));
        f.step();
        CHECK(ActorAction::usingMove(&f.action(f.user)) == nullptr);
        CHECK(f.wentOff() == Vec2f{400.f, 400.f});
        CHECK(f.hits.size() == 3);
        for (const EntityID id : {right, left, below})
            CHECK(f.wasHit(id));
        CHECK_FALSE(f.wasHit(corner));
        CHECK_FALSE(f.wasHit(friendly));
        CHECK(f.running().empty()); // it doesn't grow: over at once
    }

    TEST_CASE("an opponent's burst hits the player's side")
    {
        Fixture f;
        f.registry.get<CombatantComponent>(f.user)->side = BattleSide::Opponent;
        const EntityID player = f.fighter({440.f, 400.f}, BattleSide::Player);
        f.start(f.burst());
        f.step();
        REQUIRE(f.hits.size() == 1);
        CHECK(f.hits[0].target == player);
        CHECK(f.hits[0].attacker == f.user);
    }

    TEST_CASE("it waits for its delay, then reaches the near ones first, each once")
    {
        Fixture f;
        const EntityID near = f.fighter({430.f, 400.f});
        const EntityID far = f.fighter({490.f, 400.f});
        BurstState state = f.burst();
        state.shape.delay = 5.5f * Fixture::kDt;
        state.shape.grow = 10.f * Fixture::kDt;
        f.start(state);
        f.step(5);
        CHECK(f.hits.empty());
        f.step(4);
        CHECK(f.wasHit(near));
        CHECK_FALSE(f.wasHit(far));
        f.step(6);
        CHECK(f.wasHit(far));
        CHECK(f.running().size() == 1);
        f.step(5);
        CHECK(f.hits.size() == 2);
        CHECK(f.running().empty());
    }

    TEST_CASE("one that has jumped over it isn't hit - a hoverer is")
    {
        Fixture f;
        const EntityID over = f.fighter({440.f, 400.f});
        const EntityID hovering = f.fighter({360.f, 400.f});
        f.registry.get<ElevationComponent>(over)->z = 20.f;
        f.registry.get<ElevationComponent>(hovering)->z = 10.f;
        f.start(f.burst());
        f.step();
        CHECK_FALSE(f.wasHit(over));
        CHECK(f.wasHit(hovering));
    }

    TEST_CASE("a groundOnly one hits only who stands on the map's ground - one who jumped or stands on a rock gets nothing (D178)")
    {
        Fixture f;
        const EntityID standing = f.fighter({440.f, 400.f});
        const EntityID within = f.fighter({360.f, 400.f});
        const EntityID hovering = f.fighter({400.f, 420.f});
        const EntityID jumping = f.fighter({470.f, 400.f});
        const EntityID raised = f.fighter({330.f, 400.f});
        f.box({330.f, 400.f}, 20.f, 12.f, 15.f); // lower than the burst is high, so it protects nobody itself
        f.registry.get<ElevationComponent>(within)->z = BurstSystem::kGroundTolerance;
        f.fly(hovering, 8.f);
        f.registry.get<ElevationComponent>(jumping)->z = BurstSystem::kGroundTolerance + 0.5f;
        f.registry.get<ElevationComponent>(raised)->z = 15.f;
        const EntityID plain = f.fighter({400.f, 380.f});
        f.registry.remove<ElevationComponent>(plain); // none: on the ground
        BurstState state = f.burst();
        state.shape.groundOnly = true;
        f.start(state);
        f.step();
        for (const EntityID id : {standing, within, plain})
            CHECK(f.wasHit(id));
        for (const EntityID id : {hovering, jumping, raised})
            CHECK_FALSE(f.wasHit(id));
        CHECK(f.timesWithoutEffect(hovering) == 1);
        CHECK(f.hits.size() == 4); // so nothing for the jumper and the one on the rock
    }

    TEST_CASE("a groundOnly one has no effect on a flyer in its ellipse, told once, at any height and until it has landed (D193)")
    {
        Fixture f;
        const EntityID hovering = f.fighter({440.f, 400.f});
        const EntityID above = f.fighter({360.f, 400.f});
        const EntityID landing = f.fighter({400.f, 420.f});
        const EntityID landed = f.fighter({400.f, 380.f});
        const EntityID outside = f.fighter({480.f, 435.f}); // in the bounding box only
        const EntityID friendly = f.fighter({420.f, 400.f}, BattleSide::Player);
        f.fly(hovering, 6.f);
        f.fly(above, 48.f); // the burst is 20 high
        f.fly(landing, 0.5f, true);
        f.fly(landed, 0.f);
        f.registry.get<LocomotionComponent>(landed)->mode = OnFoot{};
        f.fly(outside, 6.f);
        f.fly(friendly, 6.f);
        BurstState state = f.burst();
        state.shape.groundOnly = true;
        state.shape.grow = 10.f * Fixture::kDt;
        f.start(state);
        f.step(15);
        for (const EntityID id : {hovering, above, landing})
        {
            CHECK(f.timesWithoutEffect(id) == 1);
            CHECK_FALSE(f.wasHit(id));
        }
        CHECK(f.wasHit(landed));
        CHECK(f.hits.size() == 4);
    }

    TEST_CASE("a wall between a groundOnly one and a flyer: nothing - another burst hits a flyer at its height")
    {
        Fixture f;
        f.box({440.f, 400.f}, 10.f, 30.f, kUnbounded);
        f.fly(f.fighter({470.f, 400.f}), 6.f);
        BurstState state = f.burst();
        state.shape.groundOnly = true;
        f.start(state);
        f.step();
        CHECK(f.hits.empty());

        Fixture g;
        const EntityID low = g.fighter({440.f, 400.f});
        const EntityID high = g.fighter({360.f, 400.f});
        g.fly(low, 6.f);
        g.fly(high, 48.f);
        g.start(g.burst());
        g.step();
        CHECK(g.wasHit(low));
        CHECK(g.hits.size() == 1);
    }

    TEST_CASE("thrown off a rock, a groundOnly one lies on the map's ground and hits who stands there - another stays up")
    {
        for (const bool groundOnly : {true, false})
        {
            CAPTURE(groundOnly);
            Fixture f;
            f.box({400.f, 400.f}, 40.f, 30.f, 30.f);
            f.registry.get<ElevationComponent>(f.user)->z = 30.f;
            const EntityID below = f.fighter({560.f, 400.f});
            f.registry.get<engine::CollisionComponent>(below)->sizeZ = 25.f; // it ends below the user's feet
            BurstState state = f.burst(200.f);
            state.aim = Vec2f{550.f, 400.f};
            state.shape.groundOnly = groundOnly;
            state.shape.delay = 1.5f * Fixture::kDt;
            f.start(state);
            f.step();
            CHECK(f.wentOff() == Vec2f{550.f, 400.f}); // the rock isn't in its way
            const float z = groundOnly ? 0.f : 30.f;
            REQUIRE(f.running().size() == 1);
            CHECK(f.registry.get<BurstComponent>(f.running()[0])->z == z);
            CHECK(f.registry.get<BurstStartComponent>(f.registry.collect<BurstStartComponent>()[0])->z == z);
            f.step(2);
            CHECK(f.wasHit(below) == groundOnly);
        }
    }

    TEST_CASE("with a range it goes off at the aim, no farther than the range, the limits and a wall let it")
    {
        struct Case
        {
            Vec2f aim;
            Vec2f at;
        };
        for (const Case &c : {Case{{400.f, 500.f}, {400.f, 500.f}}, Case{{900.f, 400.f}, {600.f, 400.f}}})
        {
            CAPTURE(c.aim.x);
            Fixture f;
            BurstState state = f.burst(200.f);
            state.aim = c.aim;
            f.start(state);
            f.step();
            CHECK(f.wentOff().x == doctest::Approx(c.at.x));
            CHECK(f.wentOff().y == doctest::Approx(c.at.y));
        }

        Fixture edge;
        edge.limits = FloatRect{{0.f, 0.f}, {480.f, 1280.f}};
        BurstState state = edge.burst(200.f);
        state.aim = Vec2f{900.f, 400.f};
        edge.start(state);
        edge.step();
        CHECK(edge.wentOff().x == doctest::Approx(480.f));

        Fixture wall;
        wall.box({500.f, 400.f}, 20.f, 60.f, kUnbounded);
        wall.start(state);
        wall.step();
        CHECK(wall.wentOff().x == doctest::Approx(490.f).epsilon(0.001));
    }

    TEST_CASE("a prop as high as it protects whoever is behind it - a lower one, or one beside the way, doesn't")
    {
        for (const float height : {10.f, 20.f, kUnbounded})
        {
            CAPTURE(height);
            Fixture f;
            f.box({440.f, 400.f}, 10.f, 30.f, height);
            const EntityID behind = f.fighter({470.f, 400.f});
            const EntityID other = f.fighter({330.f, 400.f});
            f.start(f.burst());
            f.step();
            CHECK(f.wasHit(behind) == (height < 20.f));
            CHECK(f.wasHit(other));
        }
    }

    TEST_CASE("a cast cut short lets nothing go off - a hit on its user later doesn't stop the burst")
    {
        Fixture f;
        BurstState state = f.burst();
        state.windup = 1.f;
        f.start(state);
        f.step();
        CHECK_FALSE(ActorAction::hurt(f.action(f.user), 0.2f).has_value());
        f.step(120);
        CHECK(f.running().empty());
        CHECK(f.registry.collect<BurstStartComponent>().empty());

        Fixture g;
        g.fighter({440.f, 400.f});
        state = g.burst();
        state.shape.delay = 0.1f;
        g.start(state);
        g.step();
        (void)ActorAction::hurt(g.action(g.user), 0.2f);
        g.step(10);
        CHECK(g.hits.size() == 1);
    }

    TEST_CASE("it hits nobody once its user fights no more - endAbandoned ends only such ones")
    {
        for (const bool frozen : {false, true})
        {
            Fixture f;
            f.fighter({440.f, 400.f});
            BurstState state = f.burst();
            state.shape.delay = 0.1f;
            f.start(state);
            f.step();
            BurstSystem::endAbandoned(f.registry);
            CHECK(f.running().size() == 1);
            f.registry.remove<CombatantComponent>(f.user);
            if (frozen)
                BurstSystem::endAbandoned(f.registry);
            else
                f.step();
            CHECK(f.running().empty());
            CHECK(f.hits.empty());
            CHECK(f.registry.collect<BurstStartComponent>().size() == 1); // its art plays on
        }
    }
}

} // namespace pokemon_rpg
