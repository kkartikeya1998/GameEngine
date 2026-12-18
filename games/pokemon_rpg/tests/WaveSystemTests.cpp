// Tests for WaveSystem (pokemon_rpg/ecs/battle/WaveSystem.h): the cast of an area
// move and its wave. The caster stands at (200, 200) with a 16 x 16 box (its
// middle: 200, 192); a wave is 96 px square, 16 px high, and goes 240 px at 600
// px/s, 10 px a step, starting 48 px ahead.
#include <doctest/doctest.h>

#include <algorithm>
#include <vector>

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/VelocityComponent.h"
#include "pokemon_rpg/ecs/actor/ActionComponent.h"
#include "pokemon_rpg/ecs/actor/ActorAction.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"
#include "pokemon_rpg/ecs/battle/MoveHit.h"
#include "pokemon_rpg/ecs/battle/ReserveComponent.h"
#include "pokemon_rpg/ecs/battle/WaveComponent.h"
#include "pokemon_rpg/ecs/battle/WaveSystem.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"
#include "pokemon_rpg/ecs/movement/MovementStateComponent.h"
#include "pokemon_rpg/state/WaveRenderer.h"

namespace pokemon_rpg
{
using engine::CollisionComponent;
using engine::EntityID;
using engine::FloatRect;
using engine::PositionComponent;
using engine::Registry;
using engine::Vec2f;
using engine::VelocityComponent;

namespace
{
    constexpr float kDt = 1.f / 60.f;
    constexpr WaveShape kShape{240.f, 600.f, 96.f, 16.f};

    struct Fixture
    {
        Registry registry;
        FloatRect limits{{0.f, 0.f}, {2000.f, 2000.f}};
        std::vector<MoveHit> hits;
        EntityID caster = fighter(200.f, 200.f, BattleSide::Player);

        EntityID body(float x, float y)
        {
            const EntityID id = registry.create();
            registry.add<PositionComponent>(id, x, y);
            registry.add<CollisionComponent>(id, 0.f, 0.f, 16.f, 16.f).sizeZ = 40.f;
            registry.add<VelocityComponent>(id);
            registry.add<MovementStateComponent>(id);
            registry.add<ActionComponent>(id);
            return id;
        }

        EntityID fighter(float x, float y, BattleSide side)
        {
            const EntityID id = body(x, y);
            registry.add<CombatantComponent>(id).side = side;
            return id;
        }

        void cast(Vec2f dir, float windup = 0.f)
        {
            WaveState state;
            state.dir = dir;
            state.windup = windup;
            state.shape = kShape;
            REQUIRE(ActorAction::start(*registry.get<ActionComponent>(caster), UsingMove{{}, "attack", state}));
        }

        void step(int steps = 1)
        {
            for (int i = 0; i < steps; ++i)
                WaveSystem::update(registry, limits, hits, kDt);
        }

        std::vector<EntityID> waves() { return registry.collect<WaveComponent>(); }
        std::vector<EntityID> ends() { return registry.collect<WaveEndComponent>(); }
        bool casting() { return ActorAction::usingMove(registry.get<ActionComponent>(caster)) != nullptr; }
        bool isHit(EntityID id)
        {
            return std::ranges::any_of(hits, [id](const MoveHit &hit) { return hit.target == id; });
        }
    };
}

TEST_SUITE("Wave")
{
    TEST_CASE("the cast faces the aim and turns to it as its user walks, then lets the wave go and is over")
    {
        Fixture f;
        f.cast({1.f, 0.f}, 4.5f * kDt);
        ActorAction::motion<WaveState>(f.registry.get<ActionComponent>(f.caster))->aim = Vec2f{200.f, 1000.f};
        f.step(4);
        CHECK(f.casting());
        CHECK(f.waves().empty());
        CHECK(f.registry.get<VelocityComponent>(f.caster)->vy > 0.f);
        f.registry.get<PositionComponent>(f.caster)->x = 300.f; // it walked
        f.step();
        CHECK_FALSE(f.casting());
        REQUIRE(f.waves().size() == 1);
        const auto *wave = f.registry.get<WaveComponent>(f.waves()[0]);
        CHECK(wave->attacker == f.caster);
        CHECK(wave->dir.x < 0.f); // back towards the point
        CHECK_FALSE(f.registry.has<CollisionComponent>(f.waves()[0])); // in nobody's way
    }

    TEST_CASE("a wave goes through everyone and hits each opponent in its area once, whatever stands in front")
    {
        Fixture f;
        const EntityID first = f.fighter(300.f, 200.f, BattleSide::Opponent);
        const EntityID behind = f.fighter(320.f, 200.f, BattleSide::Opponent);
        const EntityID beside = f.fighter(380.f, 230.f, BattleSide::Opponent);
        const EntityID off = f.fighter(380.f, 280.f, BattleSide::Opponent);   // below the strip, y 144 to 240
        const EntityID back = f.fighter(150.f, 200.f, BattleSide::Opponent);  // behind its user
        const EntityID friendly = f.fighter(340.f, 200.f, BattleSide::Player);
        const EntityID reserve = f.body(360.f, 200.f);
        f.registry.add<ReserveComponent>(reserve);
        f.cast({1.f, 0.f});
        f.step(30);

        CHECK(f.hits.size() == 3);
        CHECK(f.isHit(first));
        CHECK(f.isHit(behind));
        CHECK(f.isHit(beside));
        CHECK_FALSE(f.isHit(off));
        CHECK_FALSE(f.isHit(back));
        CHECK_FALSE(f.isHit(friendly));
        CHECK_FALSE(f.isHit(reserve));
        for (const MoveHit &hit : f.hits)
            CHECK(hit.attacker == f.caster);
        CHECK(f.waves().empty()); // 240 px: 24 steps
    }

    TEST_CASE("a wave goes as far as its range")
    {
        Fixture f;
        f.cast({0.f, 1.f});
        f.step(20);
        REQUIRE(f.waves().size() == 1);
        const auto *pos = f.registry.get<PositionComponent>(f.waves()[0]);
        CHECK(pos->x == doctest::Approx(200.f));
        CHECK(pos->y == doctest::Approx(192.f + 48.f + 200.f));
        CHECK(f.ends().empty());
        f.step(5);
        CHECK(f.waves().empty());
        REQUIRE(f.ends().size() == 1); // its end, for its art, is where it stopped
        const auto *end = f.registry.get<WaveEndComponent>(f.ends()[0]);
        CHECK(end->dir == Vec2f{0.f, 1.f});
        CHECK(end->size == kShape.size);
        CHECK(f.registry.get<PositionComponent>(f.ends()[0])->y == doctest::Approx(192.f + 48.f + 240.f));
        CHECK_FALSE(f.registry.has<CollisionComponent>(f.ends()[0]));
    }

    TEST_CASE("one that has jumped over the wave isn't hit, unless it comes down in it")
    {
        for (const bool comesDown : {false, true})
        {
            CAPTURE(comesDown);
            Fixture f;
            const EntityID jumper = f.fighter(330.f, 200.f, BattleSide::Opponent);
            f.registry.add<ElevationComponent>(jumper).z = 16.f; // exactly over it
            f.cast({1.f, 0.f});
            f.step(8);
            CHECK(f.hits.empty());
            if (comesDown)
                f.registry.get<ElevationComponent>(jumper)->z = 0.f;
            f.step(30);
            CHECK(f.hits.size() == (comesDown ? 1u : 0u));
        }
    }

    TEST_CASE("a wave is gone once its middle leaves the limits, and when its user fights no more")
    {
        Fixture f;
        f.limits = FloatRect{{0.f, 0.f}, {300.f, 2000.f}};
        f.cast({1.f, 0.f}); // its middle starts at 248
        f.step(4);
        CHECK(f.waves().size() == 1);
        f.step(3);
        CHECK(f.waves().empty());
        CHECK(f.ends().size() == 1);

        Fixture g;
        g.cast({1.f, 0.f});
        g.step();
        REQUIRE(g.waves().size() == 1);
        g.registry.remove<CombatantComponent>(g.caster);
        g.step();
        CHECK(g.waves().empty());
        CHECK(g.ends().size() == 1);
    }

    TEST_CASE("endAbandoned ends the waves of who fights no more, and leaves the others where they are")
    {
        Fixture f;
        f.cast({1.f, 0.f});
        f.step();
        REQUIRE(f.waves().size() == 1);
        const float x = f.registry.get<PositionComponent>(f.waves()[0])->x;
        WaveSystem::endAbandoned(f.registry);
        REQUIRE(f.waves().size() == 1);
        CHECK(f.registry.get<PositionComponent>(f.waves()[0])->x == x);

        f.registry.remove<CombatantComponent>(f.caster);
        WaveSystem::endAbandoned(f.registry);
        CHECK(f.waves().empty());
        REQUIRE(f.ends().size() == 1);
        CHECK(f.registry.get<PositionComponent>(f.ends()[0])->x == x);
    }

    TEST_CASE("a cast cut short makes no wave, and leaves its user where it is")
    {
        Fixture f;
        f.cast({1.f, 0.f}, 1.f);
        f.step();
        CHECK_FALSE(ActorAction::homeOf(f.registry.get<ActionComponent>(f.caster)).has_value());
        CHECK_FALSE(ActorAction::hurt(*f.registry.get<ActionComponent>(f.caster), 0.2f).has_value());
        f.step(120);
        CHECK(f.waves().empty());
        CHECK(f.ends().empty());
    }

    TEST_CASE("the placeholder square is the footprint, raised by the wave's z")
    {
        const FloatRect rect = WaveRenderer::rectOf({100.f, 100.f}, kShape, 10.f);
        CHECK(rect.position == Vec2f{52.f, 42.f});
        CHECK(rect.size == Vec2f{96.f, 96.f});
    }
}

} // namespace pokemon_rpg
