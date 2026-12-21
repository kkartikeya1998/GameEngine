// Tests for WaveSystem (pokemon_rpg/ecs/battle/WaveSystem.h): the cast of an area
// move and its wave. The caster stands at (200, 200) with a 16 x 16 box (its
// middle: 200, 192); a wave is 96 px wide, 20 deep and 16 high, and goes 240 px at 600
// px/s, 10 px a step; its back starts at the caster's middle.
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
    constexpr WaveShape kShape{240.f, 600.f, 96.f, 20.f, 16.f};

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

        void cast(Vec2f dir, float windup = 0.f, WaveShape shape = kShape)
        {
            WaveState state;
            state.dir = dir;
            state.windup = windup;
            state.shape = shape;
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

    TEST_CASE("it hits when its front arrives, the nearest first (D194)")
    {
        Fixture f;
        const EntityID far = f.fighter(380.f, 200.f, BattleSide::Opponent); // its box begins at 372
        const EntityID near = f.fighter(300.f, 200.f, BattleSide::Opponent); // at 292
        f.cast({1.f, 0.f});
        f.step(7); // its front is at 290
        CHECK(f.hits.empty());
        f.step();
        CHECK(f.isHit(near));
        f.step(7); // at 370
        CHECK_FALSE(f.isHit(far));
        f.step();
        CHECK(f.isHit(far));
        CHECK(f.hits.size() == 2);
    }

    TEST_CASE("at a slant it is turned: it hits across its whole width, and nobody beside it (D194)")
    {
        constexpr float d = 0.70710678f;
        for (const Vec2f dir : {Vec2f{d, d}, Vec2f{-d, d}, Vec2f{-d, -d}, Vec2f{d, -d}})
        {
            CAPTURE(dir.x);
            CAPTURE(dir.y);
            Fixture f;
            // The middle of its box that far along the way of the wave, and that far to a side of it.
            const auto opponentAt = [&](float along, float across)
            {
                return f.fighter(200.f + dir.x * along - dir.y * across, 200.f + dir.y * along + dir.x * across,
                                 BattleSide::Opponent);
            };
            const EntityID ahead = opponentAt(200.f, 0.f);
            const EntityID left = opponentAt(150.f, -50.f);
            const EntityID right = opponentAt(150.f, 50.f);
            const EntityID beside = opponentAt(150.f, 62.f); // the strip is 48 to a side, its box 11 that way
            const EntityID beyond = opponentAt(275.f, 0.f);  // it reaches 260
            const EntityID behind = opponentAt(-15.f, 0.f);
            f.cast(dir);
            f.step(30);
            for (const EntityID id : {ahead, left, right})
                CHECK(f.isHit(id));
            for (const EntityID id : {beside, beyond, behind})
                CHECK_FALSE(f.isHit(id));
            CHECK(f.hits.size() == 3);
        }
    }

    TEST_CASE("nobody is between two steps of a fast one")
    {
        Fixture f;
        for (int i = 0; i < 6; ++i)
            f.fighter(240.f + 36.f * static_cast<float>(i), 200.f, BattleSide::Opponent);
        f.cast({1.f, 0.f}, 0.f, WaveShape{240.f, 6000.f, 96.f, 4.f, 16.f}); // 100 px a step
        f.step(5);
        CHECK(f.hits.size() == 6);
        CHECK(f.waves().empty());
    }

    TEST_CASE("a wave goes as far as its range")
    {
        Fixture f;
        f.cast({0.f, 1.f});
        f.step(20);
        REQUIRE(f.waves().size() == 1);
        const auto *pos = f.registry.get<PositionComponent>(f.waves()[0]);
        CHECK(pos->x == doctest::Approx(200.f));
        CHECK(pos->y == doctest::Approx(192.f + 10.f + 200.f));
        CHECK(f.ends().empty());
        f.step(5);
        CHECK(f.waves().empty());
        REQUIRE(f.ends().size() == 1); // its end, for its art, is where it stopped
        const auto *end = f.registry.get<WaveEndComponent>(f.ends()[0]);
        CHECK(end->dir == Vec2f{0.f, 1.f});
        CHECK(end->shape.width == kShape.width);
        CHECK(end->shape.depth == kShape.depth);
        CHECK(f.registry.get<PositionComponent>(f.ends()[0])->y == doctest::Approx(192.f + 10.f + 240.f));
        CHECK_FALSE(f.registry.has<CollisionComponent>(f.ends()[0]));
    }

    TEST_CASE("one that has jumped over the wave isn't hit, unless it comes down in it - behind it it is safe")
    {
        // Its box is 322 to 338: the wave is under it in steps 11 to 14.
        for (const int landsAfter : {12, 16})
        {
            CAPTURE(landsAfter);
            Fixture f;
            const EntityID jumper = f.fighter(330.f, 200.f, BattleSide::Opponent);
            f.registry.add<ElevationComponent>(jumper).z = 16.f; // exactly over it
            f.cast({1.f, 0.f});
            f.step(landsAfter);
            CHECK(f.hits.empty());
            f.registry.get<ElevationComponent>(jumper)->z = 0.f;
            f.step(30);
            CHECK(f.hits.size() == (landsAfter == 12 ? 1u : 0u));
        }
    }

    TEST_CASE("a wave is gone once its middle leaves the limits, and when its user fights no more")
    {
        Fixture f;
        f.limits = FloatRect{{0.f, 0.f}, {300.f, 2000.f}};
        f.cast({1.f, 0.f}); // its middle starts at 210
        f.step(8);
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

    TEST_CASE("the placeholder is the upright box around the footprint, raised by the wave's z")
    {
        CHECK(WaveRenderer::rectOf({100.f, 100.f}, {1.f, 0.f}, kShape, 10.f) ==
              FloatRect{{90.f, 42.f}, {20.f, 96.f}});
        CHECK(WaveRenderer::rectOf({100.f, 100.f}, {0.f, 1.f}, kShape, 10.f) ==
              FloatRect{{52.f, 80.f}, {96.f, 20.f}});
    }
}

} // namespace pokemon_rpg
