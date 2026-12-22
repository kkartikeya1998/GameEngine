// Tests for BattleBounds (pokemon_rpg/session/BattleBounds.h, docs/14_trainer_battle
// T03, D142, D149): the edge of a battle's field, as the session's navigation
// gives it to walks, dashes and free spots. The field is x and y 200-400 of an
// open map of 640 x 640 px. Everyone has a 16 x 16 box whose bottom centre is
// their position, so the farthest right a box fits in is at x 392.
#include <doctest/doctest.h>

#include <algorithm>
#include <vector>

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/DirectionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/VelocityComponent.h"
#include "engine/physics/SpatialIndex.h"
#include "engine/utility/Random.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/ecs/actor/ActionComponent.h"
#include "pokemon_rpg/ecs/actor/ActorAction.h"
#include "pokemon_rpg/ecs/actor/ActorIntentComponent.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"
#include "pokemon_rpg/ecs/battle/DashState.h"
#include "pokemon_rpg/ecs/battle/MoveHit.h"
#include "pokemon_rpg/ecs/battle/MoveMotionSystem.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"
#include "pokemon_rpg/ecs/movement/FreeMovementComponent.h"
#include "pokemon_rpg/ecs/movement/MovementStateComponent.h"
#include "pokemon_rpg/ecs/movement/MovementSystem.h"
#include "pokemon_rpg/ecs/npc/CreatureAISystem.h"
#include "pokemon_rpg/ecs/npc/WanderAIComponent.h"
#include "pokemon_rpg/ecs/presence/Presence.h"
#include "pokemon_rpg/session/BattleBounds.h"
#include "pokemon_rpg/session/SessionNavigation.h"
#include "pokemon_rpg/session/SessionSpatial.h"
#include "pokemon_rpg/world/Map.h"

namespace pokemon_rpg
{
using engine::AABB;
using engine::CollisionComponent;
using engine::DirectionComponent;
using engine::EntityID;
using engine::NullEntity;
using engine::PositionComponent;
using engine::Random;
using engine::Registry;
using engine::SpatialIndex;
using engine::Vec2f;
using engine::VelocityComponent;
using engine::Volume;

namespace
{
    constexpr float T = 64.f;
    constexpr float kDt = 1.f / 60.f;

    struct Fixture
    {
        Map map{10, 10, T};
        Registry registry;
        SpatialIndex spatial;
        BattleBounds bounds;
        SessionNavigation navigation{map, registry, spatial, &bounds};
        std::vector<MoveHit> hits;

        Fixture()
        {
            SessionSpatial::rebuild(spatial, registry, map); // sizes the grid
            bounds.area = BattleArea::rectangle({{200.f, 200.f}, {200.f, 200.f}});
        }

        // Walks at 60 px/s, 1 px a step.
        EntityID walker(float x, float y)
        {
            const EntityID id = registry.create();
            registry.add<PositionComponent>(id, x, y);
            registry.add<CollisionComponent>(id, 0.f, 0.f, 16.f, 16.f);
            registry.add<VelocityComponent>(id);
            registry.add<DirectionComponent>(id);
            registry.add<MovementStateComponent>(id);
            registry.add<FreeMovementComponent>(id, 60.f, 1.f);
            registry.add<ActorIntentComponent>(id);
            SessionSpatial::reindex(spatial, registry, id, T);
            return id;
        }

        EntityID fighter(float x, float y, BattleSide side = BattleSide::Player)
        {
            const EntityID id = walker(x, y);
            registry.add<CombatantComponent>(id).side = side;
            registry.add<ActionComponent>(id);
            bounds.fighters.push_back(id);
            return id;
        }

        void step(EntityID id)
        {
            MovementSystem::update(registry, id, navigation, {}, {}, kDt);
            SessionSpatial::reindex(spatial, registry, id, T);
        }

        void walk(EntityID id, Vec2f direction, int steps)
        {
            registry.get<ActorIntentComponent>(id)->move = direction;
            for (int i = 0; i < steps; ++i)
                step(id);
        }

        // Dashes right, up to 192 px at 896 px/s, until it is over; the farthest x reached.
        float dashRight(EntityID id)
        {
            DashState dash;
            dash.origin = at(id);
            dash.dir = {1.f, 0.f};
            dash.maxDistance = 192.f;
            dash.speed = 896.f;
            dash.phase = DashPhase::Out;
            REQUIRE(ActorAction::start(*registry.get<ActionComponent>(id), UsingMove{{}, "walk", dash}));
            float farthest = at(id).x;
            for (int i = 0; i < 120 && ActorAction::usingMove(registry.get<ActionComponent>(id)); ++i)
            {
                MoveMotionSystem::update(registry, navigation, spatial, hits, kDt);
                farthest = std::max(farthest, at(id).x);
            }
            CHECK_FALSE(ActorAction::usingMove(registry.get<ActionComponent>(id)));
            return farthest;
        }

        Vec2f at(EntityID id) const
        {
            const auto *position = registry.get<PositionComponent>(id);
            REQUIRE(position != nullptr);
            return {position->x, position->y};
        }
    };
}

TEST_SUITE("BattleBounds")
{
    TEST_CASE("who fights must be wholly inside, everyone else wholly outside, at every height")
    {
        Fixture f;
        const EntityID fighter = f.fighter(300.f, 300.f);
        const EntityID other = f.walker(50.f, 50.f);
        const auto blocked = [&](const AABB &box, EntityID self) { return f.navigation.isBlocked(Volume{box}, self); };
        const AABB inside{384.f, 220.f, 16.f, 16.f}; // up to the edge
        const AABB across{385.f, 220.f, 16.f, 16.f};
        const AABB outside{400.f, 220.f, 16.f, 16.f};

        CHECK_FALSE(blocked(inside, fighter));
        CHECK(blocked(across, fighter));
        CHECK(blocked(outside, fighter));
        CHECK(blocked(inside, other));
        CHECK(blocked(across, other));
        CHECK_FALSE(blocked(outside, other));
        CHECK(blocked(inside, NullEntity)); // nobody in particular doesn't fight

        CHECK(f.navigation.isBlocked(Volume{across, {100.f, 200.f}}, fighter)); // in the air
        CHECK(f.navigation.isBlocked(Volume{across, {100.f, 200.f}}, other));
        // Neither the map's bounds nor its tiles change.
        CHECK(f.navigation.inBounds(across));
        CHECK(f.navigation.isPassable(across, Traversal::Walking));
    }

    TEST_CASE("a push stops at the edge, and along it goes on (D240)")
    {
        Fixture f;
        const EntityID fighter = f.fighter(380.f, 300.f);
        f.registry.get<ActionComponent>(fighter)->state = Hurt{10.f, {300.f, 60.f}}; // 5 and 1 px a step
        for (int i = 0; i < 12; ++i)
            f.step(fighter);
        CHECK(f.at(fighter).x == doctest::Approx(390.f)); // its box ends at 398, 5 px more would cross
        CHECK(f.at(fighter).y == doctest::Approx(312.f));
    }

    TEST_CASE("who fights is pushed through somebody who doesn't (D181)")
    {
        Fixture f;
        f.bounds.area.reset();
        const EntityID fighter = f.fighter(300.f, 300.f);
        const EntityID other = f.walker(330.f, 300.f);
        f.registry.add<ElevationComponent>(other); // a mover
        f.registry.get<ActionComponent>(fighter)->state = Hurt{10.f, {300.f, 0.f}};
        for (int i = 0; i < 12; ++i)
            f.step(fighter);
        CHECK(f.at(fighter).x == doctest::Approx(360.f));
    }

    TEST_CASE("without an area there is no edge, for who fights and for who doesn't")
    {
        Fixture f;
        f.bounds.area.reset();
        const EntityID fighter = f.fighter(380.f, 300.f);
        const EntityID other = f.walker(150.f, 350.f);
        f.walk(fighter, {1.f, 0.f}, 60);
        f.walk(other, {1.f, 0.f}, 60);
        CHECK(f.at(fighter).x == doctest::Approx(440.f));
        CHECK(f.at(other).x == doctest::Approx(210.f));
    }

    TEST_CASE("a walk stops at the edge from inside, and slides along it")
    {
        Fixture f;
        const EntityID fighter = f.fighter(380.f, 300.f);
        f.walk(fighter, {1.f, 0.f}, 60);
        CHECK(f.at(fighter).x <= 392.f);
        CHECK(f.at(fighter).x > 390.f);
        CHECK(f.at(fighter).y == 300.f);
        CHECK(f.registry.get<MovementStateComponent>(fighter)->current == MovementState::Idle);

        f.walk(fighter, {1.f, 1.f}, 60); // 0.7 px a step along each axis
        CHECK(f.at(fighter).x <= 392.f);
        CHECK(f.at(fighter).y == doctest::Approx(342.4f).epsilon(0.01));

        f.walk(fighter, {-1.f, 0.f}, 60); // and away from it again
        CHECK(f.at(fighter).x < 335.f);
    }

    TEST_CASE("a walk stops at the edge from outside")
    {
        Fixture f;
        const EntityID other = f.walker(150.f, 300.f);
        f.walk(other, {1.f, 0.f}, 120);
        CHECK(f.at(other).x <= 192.f); // its box ends at 200
        CHECK(f.at(other).x > 190.f);
    }

    TEST_CASE("a wanderer on its way into the field stays outside, wherever it goes next")
    {
        Fixture f;
        GameConfig config;
        config.tileSize = T;
        Random random{1};
        const EntityID wanderer = f.walker(150.f, 300.f);
        WanderAIComponent &ai = f.registry.add<WanderAIComponent>(wanderer);
        ai.state = CreatureState::Moving;
        ai.targetX = 300.f;
        ai.targetY = 300.f;

        float farthest = 0.f;
        bool entered = false;
        for (int i = 0; i < 30 * 60; ++i)
        {
            CreatureAISystem::update(f.registry, config, random, kDt);
            f.step(wanderer);
            const Vec2f at = f.at(wanderer);
            if (i < 60)
                farthest = std::max(farthest, at.x);
            entered = entered || f.bounds.area->overlapsBox({at.x - 8.f, at.y - 16.f, 16.f, 16.f});
        }
        CHECK(farthest > 190.f); // it came up to the edge
        CHECK_FALSE(entered);
    }

    TEST_CASE("a circle stops both kinds too")
    {
        Fixture f;
        f.bounds.area = BattleArea::circle({300.f, 300.f}, 100.f);
        const EntityID fighter = f.fighter(300.f, 300.f);
        f.walk(fighter, {1.f, 0.f}, 120);
        // Its upper right corner, 16 px above the centre, is on the circle: 98.7 px right of it.
        CHECK(f.at(fighter).x <= 390.8f);
        CHECK(f.at(fighter).x > 389.f);

        const EntityID other = f.walker(150.f, 300.f);
        f.walk(other, {1.f, 0.f}, 120);
        CHECK(f.at(other).x <= 192.f);
        CHECK(f.at(other).x > 190.f);
    }

    TEST_CASE("a dash turns at the edge without a hit, and one at somebody beside the edge still hits")
    {
        Fixture f;
        const EntityID player = f.fighter(300.f, 300.f);
        const float farthest = f.dashRight(player); // its range would take it to 492
        CHECK(farthest <= 392.f);
        CHECK(farthest > 383.f); // it stops short by less than a sub-step, half its box
        CHECK(f.at(player) == Vec2f{300.f, 300.f});
        CHECK(f.hits.empty());

        const EntityID opponent = f.fighter(392.f, 300.f, BattleSide::Opponent);
        CHECK(f.dashRight(player) == doctest::Approx(376.f).epsilon(0.001)); // its box ends where the opponent's begins
        REQUIRE(f.hits.size() == 1);
        CHECK(f.hits[0].target == opponent);
        CHECK(f.at(player) == Vec2f{300.f, 300.f});
    }

    TEST_CASE("a dash off the edge itself ends where it began")
    {
        Fixture f;
        const EntityID player = f.fighter(392.f, 300.f);
        CHECK(f.dashRight(player) == 392.f);
        CHECK(f.at(player) == Vec2f{392.f, 300.f});
    }

    TEST_CASE("who comes into the fight at the edge finds a spot inside, who doesn't fight one outside")
    {
        Fixture f;
        const EntityID next = f.fighter(396.f, 300.f);
        REQUIRE(Presence::leave(f.registry, f.spatial, next));
        REQUIRE(Presence::comeBack(f.registry, f.spatial, f.navigation, next, T));
        CHECK(f.at(next) == Vec2f{392.f, 300.f});

        const EntityID other = f.walker(396.f, 350.f);
        REQUIRE(Presence::leave(f.registry, f.spatial, other));
        REQUIRE(Presence::comeBack(f.registry, f.spatial, f.navigation, other, T));
        CHECK(f.at(other) == Vec2f{408.f, 350.f});
    }
}

} // namespace pokemon_rpg
