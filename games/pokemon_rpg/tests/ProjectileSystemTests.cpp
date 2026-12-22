// Tests for ProjectileSystem (pokemon_rpg/ecs/battle/ProjectileSystem.h): the cast of
// a projectile move and its flight. The caster stands at (200, 204) with a 16 x 16 box
// (its middle: 200, 196), which is tile (3, 3) of a map of 64 px tiles; a projectile is
// a cube of 16 px whose middle is 16 px up, and flies 240 px at 600 px/s, 10 px a step.
#include <doctest/doctest.h>

#include <vector>

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/VelocityComponent.h"
#include "engine/physics/SpatialIndex.h"
#include "pokemon_rpg/ecs/actor/ActionComponent.h"
#include "pokemon_rpg/ecs/actor/ActorAction.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"
#include "pokemon_rpg/ecs/battle/MoveHit.h"
#include "pokemon_rpg/ecs/battle/ProjectileComponent.h"
#include "pokemon_rpg/ecs/battle/ProjectileSystem.h"
#include "pokemon_rpg/ecs/battle/ReserveComponent.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"
#include "pokemon_rpg/ecs/movement/MovementStateComponent.h"
#include "pokemon_rpg/session/SessionNavigation.h"
#include "pokemon_rpg/world/Map.h"

namespace pokemon_rpg
{
using engine::CollisionComponent;
using engine::EntityID;
using engine::FloatRect;
using engine::PositionComponent;
using engine::Registry;
using engine::SpatialIndex;
using engine::Vec2f;
using engine::VelocityComponent;
using engine::kUnbounded;

namespace
{
    constexpr float kDt = 1.f / 60.f;
    constexpr ProjectileShape kShape{240.f, 600.f, 16.f, 16.f};

    struct Fixture
    {
        Registry registry;
        Map map{20, 20, 64};
        SpatialIndex spatial;
        SessionNavigation navigation{map, registry, spatial};
        FloatRect limits{{0.f, 0.f}, {1280.f, 1280.f}};
        std::vector<MoveHit> hits;
        EntityID caster = fighter(200.f, BattleSide::Player);

        // Its box is width x 16, its bottom centre at (x, y).
        EntityID box(float x, float width, float height, float y = 204.f)
        {
            const EntityID id = registry.create();
            registry.add<PositionComponent>(id, x, y);
            auto &collision = registry.add<CollisionComponent>(id, 0.f, 0.f, width, 16.f);
            collision.sizeZ = height;
            spatial.insert(id, collision.resolve(x, y));
            return id;
        }

        EntityID body(float x, float width = 16.f, float y = 204.f)
        {
            const EntityID id = box(x, width, 40.f, y);
            registry.add<VelocityComponent>(id);
            registry.add<MovementStateComponent>(id);
            registry.add<ElevationComponent>(id);
            registry.add<ActionComponent>(id);
            return id;
        }

        EntityID fighter(float x, BattleSide side, float width = 16.f, float y = 204.f)
        {
            const EntityID id = body(x, width, y);
            registry.add<CombatantComponent>(id).side = side;
            return id;
        }

        void cast(Vec2f dir, float windup = 0.f, const ProjectileShape &shape = kShape)
        {
            ProjectileState state;
            state.dir = dir;
            state.windup = windup;
            state.shape = shape;
            REQUIRE(ActorAction::start(*registry.get<ActionComponent>(caster), UsingMove{{}, "attack", state}));
        }

        void step(int steps = 1)
        {
            for (int i = 0; i < steps; ++i)
                ProjectileSystem::update(registry, navigation, spatial, limits, hits, kDt);
        }

        std::vector<EntityID> flying() { return registry.collect<ProjectileComponent>(); }
        std::vector<EntityID> ends() { return registry.collect<ProjectileEndComponent>(); }
        // Where the only one was over.
        Vec2f end()
        {
            CHECK(flying().empty());
            REQUIRE(ends().size() == 1);
            const auto *pos = registry.get<PositionComponent>(ends()[0]);
            return {pos->x, pos->y};
        }
        float endZ() { return registry.get<ProjectileEndComponent>(ends()[0])->z; }
    };

    doctest::Approx about(float value) { return doctest::Approx(value).epsilon(0.001); }
}

TEST_SUITE("Projectile")
{
    TEST_CASE("the cast turns to the aim as its user walks, then lets go at its middle and height, and its user is free")
    {
        Fixture f;
        f.registry.get<ElevationComponent>(f.caster)->z = 10.f;
        f.cast({1.f, 0.f}, 4.5f * kDt);
        ActorAction::motion<ProjectileState>(f.registry.get<ActionComponent>(f.caster))->aim = Vec2f{300.f, 1000.f};
        f.step(4);
        CHECK(f.flying().empty());
        CHECK(f.registry.get<VelocityComponent>(f.caster)->vy > 0.f);
        f.registry.get<PositionComponent>(f.caster)->x = 300.f; // it walked
        f.step();
        CHECK(ActorAction::usingMove(f.registry.get<ActionComponent>(f.caster)) == nullptr);
        REQUIRE(f.flying().size() == 1);
        const EntityID id = f.flying()[0];
        CHECK(f.registry.get<ProjectileComponent>(id)->attacker == f.caster);
        CHECK(f.registry.get<ProjectileComponent>(id)->dir == Vec2f{0.f, 1.f});
        CHECK(f.registry.get<ProjectileComponent>(id)->z == 26.f);
        CHECK(f.registry.get<PositionComponent>(id)->x == about(300.f));
        CHECK(f.registry.get<PositionComponent>(id)->y == about(206.f)); // its first step
        CHECK_FALSE(f.registry.has<CollisionComponent>(id)); // in nobody's way
    }

    TEST_CASE("a cast cut short lets nothing go")
    {
        Fixture f;
        f.cast({1.f, 0.f}, 1.f);
        f.step();
        CHECK_FALSE(ActorAction::hurt(*f.registry.get<ActionComponent>(f.caster), 0.2f).has_value());
        f.step(120);
        CHECK(f.flying().empty());
        CHECK(f.ends().empty());
    }

    TEST_CASE("it hits the first opponent on its way only, is over on its middle, and passes everyone else")
    {
        Fixture f;
        f.fighter(330.f, BattleSide::Opponent); // behind the other, though made before it
        const EntityID first = f.fighter(300.f, BattleSide::Opponent);
        f.fighter(240.f, BattleSide::Player);
        f.registry.add<ReserveComponent>(f.body(260.f));
        f.fighter(150.f, BattleSide::Opponent); // behind its user
        f.cast({1.f, 0.f});
        f.step(40);
        REQUIRE(f.hits.size() == 1);
        CHECK(f.hits[0].target == first);
        CHECK(f.hits[0].attacker == f.caster);
        CHECK(f.end().x == about(300.f));
        CHECK(f.end().y == about(196.f));
    }

    TEST_CASE("an opponent's projectile hits the player's side")
    {
        Fixture f;
        f.registry.get<CombatantComponent>(f.caster)->side = BattleSide::Opponent;
        const EntityID player = f.fighter(300.f, BattleSide::Player);
        f.cast({1.f, 0.f});
        f.step(40);
        REQUIRE(f.hits.size() == 1);
        CHECK(f.hits[0].target == player);
    }

    TEST_CASE("it goes as far as its range, and is over there")
    {
        Fixture f;
        f.cast({0.f, 1.f});
        f.step(20);
        CHECK(f.flying().size() == 1);
        f.step(5);
        CHECK(f.end().y == about(196.f + 240.f));
        CHECK(f.endZ() == 16.f);
        CHECK(f.hits.empty());
    }

    TEST_CASE("one that has jumped over it isn't hit and doesn't stop it - a hoverer is hit")
    {
        for (const bool over : {true, false})
        {
            CAPTURE(over);
            Fixture f;
            const EntityID near = f.fighter(300.f, BattleSide::Opponent);
            const EntityID far = f.fighter(340.f, BattleSide::Opponent);
            f.registry.get<ElevationComponent>(near)->z = over ? 24.f : 18.f; // it reaches from 8 to 24
            f.cast({1.f, 0.f});
            f.step(40);
            REQUIRE(f.hits.size() == 1);
            CHECK(f.hits[0].target == (over ? far : near));
            CHECK(f.end().x == about(over ? 340.f : 300.f));
            CHECK(f.endZ() == (over ? 16.f : 18.f)); // not below the hoverer's feet
        }
    }

    TEST_CASE("from every side and at a slant it is over on its target's middle, also when it only grazes it")
    {
        struct Case
        {
            Vec2f dir;
            Vec2f target; // its middle, from the caster's
        };
        for (const Case &c : {Case{{1.f, 0.f}, {100.f, 6.f}}, Case{{-1.f, 0.f}, {-100.f, -6.f}},
                              Case{{0.f, 1.f}, {6.f, 100.f}}, Case{{0.f, -1.f}, {-6.f, -100.f}},
                              Case{{0.8f, 0.6f}, {80.f, 60.f}}, Case{{-0.8f, 0.6f}, {-80.f, 50.f}}})
        {
            CAPTURE(c.dir.x);
            CAPTURE(c.dir.y);
            Fixture f;
            const EntityID target = f.fighter(200.f + c.target.x, BattleSide::Opponent, 16.f, 204.f + c.target.y);
            f.cast(c.dir);
            f.step(40);
            REQUIRE(f.hits.size() == 1);
            CHECK(f.hits[0].target == target);
            CHECK(f.end().x == about(200.f + c.target.x));
            CHECK(f.end().y == about(196.f + c.target.y));
            CHECK(f.endZ() == 16.f);
        }
    }

    TEST_CASE("on a hit its height is kept within the body: under the top of a low one, its own on one without a top")
    {
        for (const bool low : {true, false})
        {
            CAPTURE(low);
            Fixture f;
            const EntityID target = f.fighter(300.f, BattleSide::Opponent);
            f.registry.get<CollisionComponent>(target)->sizeZ = low ? 10.f : kUnbounded; // the cube: 8 to 24
            f.cast({1.f, 0.f});
            f.step(40);
            REQUIRE(f.hits.size() == 1);
            CHECK(f.end().x == about(300.f));
            CHECK(f.endZ() == (low ? 10.f : 16.f));
        }
    }

    TEST_CASE("a target that is gone right after the hit leaves the end on its middle")
    {
        Fixture f;
        const EntityID target = f.fighter(300.f, BattleSide::Opponent);
        f.cast({1.f, 0.f});
        for (int i = 0; i < 40 && f.hits.empty(); ++i)
            f.step();
        REQUIRE(f.hits.size() == 1);
        f.registry.destroy(target);
        CHECK(f.end().x == about(300.f));
        CHECK(f.end().y == about(196.f));
        CHECK(f.endZ() == 16.f);
    }

    TEST_CASE("however fast, it passes through no thin target and no thin prop")
    {
        const ProjectileShape fast{240.f, 60000.f, 16.f, 16.f}; // all the way in one step
        Fixture f;
        const EntityID thin = f.fighter(300.f, BattleSide::Opponent, 2.f);
        f.cast({1.f, 0.f}, 0.f, fast);
        f.step();
        REQUIRE(f.hits.size() == 1);
        CHECK(f.hits[0].target == thin);
        CHECK(f.end().x == about(300.f));

        Fixture g;
        g.box(300.f, 2.f, kUnbounded);
        g.fighter(340.f, BattleSide::Opponent);
        g.cast({1.f, 0.f}, 0.f, fast);
        g.step();
        CHECK(g.hits.empty());
        CHECK(g.end().x == about(299.f)); // its middle
    }

    TEST_CASE("a prop below it, or one that isn't solid, is no obstacle")
    {
        Fixture f;
        f.box(260.f, 16.f, 8.f);
        f.registry.get<CollisionComponent>(f.box(280.f, 16.f, kUnbounded))->solid = false;
        f.fighter(340.f, BattleSide::Opponent);
        f.cast({1.f, 0.f});
        f.step(40);
        CHECK(f.hits.size() == 1);
    }

    TEST_CASE("a wall stops it, water doesn't, and it flies along a wall beside its user")
    {
        Fixture f;
        for (int x = 0; x < 20; ++x)
            f.map.tile_at(x, 2).setTerrain(TerrainType::Wall); // down to y 192: 4 px into its cube
        f.map.tile_at(4, 3).setTerrain(TerrainType::Water);
        f.map.tile_at(5, 3).setTerrain(TerrainType::Wall); // from x 320
        f.fighter(400.f, BattleSide::Opponent);
        f.cast({1.f, 0.f});
        f.step(40);
        CHECK(f.hits.empty());
        CHECK(f.end().x > 318.f);
        CHECK(f.end().x <= 320.f);
    }

    TEST_CASE("it is over at the edge of the limits and of the map, and when its user fights no more")
    {
        Fixture f;
        f.limits = FloatRect{{0.f, 0.f}, {300.f, 1280.f}};
        f.cast({1.f, 0.f});
        f.step(20);
        CHECK(f.end().x == doctest::Approx(300.f).epsilon(0.05));

        Fixture g;
        g.cast({-1.f, 0.f});
        g.step(30);
        CHECK(g.end().x >= 0.f);
        CHECK(g.end().x < 2.f);

        Fixture h;
        h.cast({1.f, 0.f});
        h.step();
        h.registry.remove<CombatantComponent>(h.caster);
        h.step();
        CHECK(h.end().x == about(210.f));
    }

    TEST_CASE("endAbandoned ends those of who fights no more, and leaves the others where they are")
    {
        Fixture f;
        f.cast({1.f, 0.f});
        f.step();
        ProjectileSystem::endAbandoned(f.registry);
        REQUIRE(f.flying().size() == 1);
        CHECK(f.registry.get<PositionComponent>(f.flying()[0])->x == about(210.f));
        f.registry.remove<CombatantComponent>(f.caster);
        ProjectileSystem::endAbandoned(f.registry);
        CHECK(f.end().x == about(210.f));
    }
}

} // namespace pokemon_rpg
