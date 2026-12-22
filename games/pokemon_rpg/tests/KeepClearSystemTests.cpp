// Tests for KeepClearSystem (pokemon_rpg/ecs/npc/KeepClearSystem.h): who wanders outside
// the battle leaves its circle and stays out (D181). Steps run as the session's
// do: the wander AI where a test needs it, KeepClear, then MovementSystem.
#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/DirectionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/VelocityComponent.h"
#include "engine/utility/Random.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/ecs/actor/ActorIntentComponent.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"
#include "pokemon_rpg/ecs/battle/ReserveComponent.h"
#include "pokemon_rpg/ecs/movement/FreeMovementComponent.h"
#include "pokemon_rpg/ecs/movement/LocomotionComponent.h"
#include "pokemon_rpg/ecs/movement/MovementStateComponent.h"
#include "pokemon_rpg/ecs/movement/MovementSystem.h"
#include "pokemon_rpg/ecs/npc/CreatureAISystem.h"
#include "pokemon_rpg/ecs/npc/KeepClearSystem.h"
#include "pokemon_rpg/ecs/npc/WanderAIComponent.h"

namespace pokemon_rpg
{
using engine::AABB;
using engine::DirectionComponent;
using engine::EntityID;
using engine::PositionComponent;
using engine::Random;
using engine::Registry;
using engine::Vec2f;
using engine::VelocityComponent;
using engine::Volume;

namespace
{
    constexpr float kDt = 1.f / 60.f;
    constexpr float kSpeed = 60.f; // 1 px a step
    constexpr float kRadius = 100.f;
    constexpr float kRounding = 0.01f; // px

    // Nothing blocks anywhere.
    struct OpenNavigation final : INavigationQuery
    {
        bool inBounds(const AABB &) const override { return true; }
        bool isPassable(const AABB &, Traversal) const override { return true; }
        bool isBlocked(const Volume &, EntityID) const override { return false; }
        Floor floorUnder(const Volume &, EntityID) const override { return {}; }
    };

    struct Fixture
    {
        Registry registry;
        GameConfig config;
        Random random{1};
        OpenNavigation navigation;
        Vec2f centre{500.f, 500.f};

        // A wanderer at `fromCentre` from the circle's middle, idle for long.
        EntityID wanderer(Vec2f fromCentre)
        {
            const EntityID id = registry.create();
            registry.add<PositionComponent>(id, centre.x + fromCentre.x, centre.y + fromCentre.y);
            registry.add<VelocityComponent>(id);
            registry.add<DirectionComponent>(id);
            registry.add<MovementStateComponent>(id);
            registry.add<ActorIntentComponent>(id);
            registry.add<FreeMovementComponent>(id, kSpeed, 1.f);
            registry.add<WanderAIComponent>(id).stateTimer = 1000.f;
            return id;
        }

        // Sends `id` to `fromCentre`; it never gives up.
        void sendTo(EntityID id, Vec2f fromCentre)
        {
            auto &ai = *registry.get<WanderAIComponent>(id);
            ai.state = CreatureState::Moving;
            ai.targetX = centre.x + fromCentre.x;
            ai.targetY = centre.y + fromCentre.y;
            ai.giveUpAfter = 1000.f;
        }

        Vec2f &moveOf(EntityID id) { return registry.get<ActorIntentComponent>(id)->move; }

        Vec2f fromCentre(EntityID id) const
        {
            const auto *pos = registry.get<PositionComponent>(id);
            return Vec2f{pos->x, pos->y} - centre;
        }
        float distance(EntityID id) const
        {
            const Vec2f at = fromCentre(id);
            return std::hypot(at.x, at.y);
        }

        void keepClear() { KeepClearSystem::update(registry, centre, kRadius, kDt); }

        void step(EntityID id, bool battle = true)
        {
            CreatureAISystem::update(registry, config, random, kDt);
            if (battle)
                keepClear();
            MovementSystem::update(registry, id, navigation, VerticalMotion::jumpOf(config.jump, config.tileSize),
                                   VerticalMotion::hoverOf(config.flight, config.tileSize), kDt);
        }
    };
}

TEST_SUITE("KeepClearSystem")
{
    TEST_CASE("who is inside walks straight out, whatever it was about to do, and then stands")
    {
        Fixture f;
        const EntityID idle = f.wanderer({30.f, 40.f});
        for (int i = 0; i < 40; ++i)
            f.step(idle);
        CHECK(f.fromCentre(idle).x == doctest::Approx(54.f).epsilon(0.001)); // 50 + 40 px out, the same way; 40 steps of rounding
        CHECK(f.fromCentre(idle).y == doctest::Approx(72.f).epsilon(0.001));
        for (int i = 0; i < 60; ++i)
            f.step(idle);
        CHECK(f.distance(idle) > kRadius);
        CHECK(f.distance(idle) < kRadius + 2.f);

        const EntityID walker = f.wanderer({50.f, 0.f});
        f.sendTo(walker, {-300.f, 0.f});
        f.step(walker);
        CHECK(f.fromCentre(walker).x == doctest::Approx(51.f));
    }

    TEST_CASE("one in the very middle, or on the edge, finds a way out")
    {
        Fixture f;
        const EntityID middle = f.wanderer({0.f, 0.f});
        const EntityID edge = f.wanderer({kRadius, 0.f});
        for (int i = 0; i < 110; ++i)
            f.step(middle);
        CHECK(f.distance(middle) > kRadius);
        f.step(edge);
        CHECK(f.distance(edge) > kRadius);
    }

    TEST_CASE("one that walks at the circle goes along its edge and never in - after the battle it crosses it")
    {
        Fixture f;
        const EntityID id = f.wanderer({-130.f, 0.f});
        f.sendTo(id, {80.f, -100.f}); // outside, beyond the circle
        float nearest = f.distance(id);
        int steps = 0;
        for (; steps < 1500 && f.registry.get<WanderAIComponent>(id)->state == CreatureState::Moving; ++steps)
        {
            f.step(id);
            nearest = std::min(nearest, f.distance(id));
        }
        CHECK(steps < 1500); // it arrived
        CHECK(nearest > kRadius - kRounding);
        CHECK(nearest < kRadius + 2.f); // it went along the edge

        f.sendTo(id, {0.f, 0.f});
        for (int i = 0; i < 300; ++i)
        {
            f.step(id);
            REQUIRE(f.distance(id) > kRadius - kRounding);
        }
        for (int i = 0; i < 110; ++i) // it arrives, and is still idle there
            f.step(id, false);
        CHECK(f.distance(id) < 3.f); // it wanders as before
    }

    TEST_CASE("a way that doesn't lead in is left alone")
    {
        Fixture f;
        const EntityID far = f.wanderer({-150.f, 0.f});
        const EntityID leaving = f.wanderer({kRadius + 0.5f, 0.f});
        f.moveOf(far) = {1.f, 0.f}; // at it, but not there yet
        f.moveOf(leaving) = {0.6f, 0.8f};
        f.keepClear();
        CHECK(f.moveOf(far) == Vec2f{1.f, 0.f});
        CHECK(f.moveOf(leaving) == Vec2f{0.6f, 0.8f});
    }

    TEST_CASE("the circle moves over one that is out: it walks out again")
    {
        Fixture f;
        const EntityID id = f.wanderer({110.f, 0.f});
        f.step(id);
        CHECK(f.fromCentre(id).x == 110.f); // it stands
        f.centre.x += 50.f;                 // now 60 from its middle
        for (int i = 0; i < 45; ++i)
            f.step(id);
        CHECK(f.distance(id) > kRadius);
    }

    TEST_CASE("who is in the battle is left alone, fighting or in reserve")
    {
        Fixture f;
        const EntityID fighter = f.wanderer({30.f, 0.f});
        const EntityID reserve = f.wanderer({60.f, 0.f});
        f.registry.add<CombatantComponent>(fighter);
        f.registry.add<ReserveComponent>(reserve);
        for (EntityID id : {fighter, reserve})
            f.moveOf(id) = {-1.f, 0.f};
        f.keepClear();
        for (EntityID id : {fighter, reserve})
            CHECK(f.moveOf(id) == Vec2f{-1.f, 0.f});
    }

    TEST_CASE("one that hops or comes down to land does that first, standing")
    {
        Fixture f;
        const EntityID hopper = f.wanderer({50.f, 0.f});
        f.registry.get<WanderAIComponent>(hopper)->state = CreatureState::Jumping;
        const EntityID lander = f.wanderer({50.f, 0.f});
        Flying landing;
        landing.landing = true;
        f.registry.add<LocomotionComponent>(lander).mode = landing;
        f.keepClear();
        CHECK(f.moveOf(hopper) == Vec2f{0.f, 0.f});
        CHECK(f.moveOf(lander) == Vec2f{0.f, 0.f});

        f.registry.get<WanderAIComponent>(hopper)->state = CreatureState::Idle;
        f.registry.get<LocomotionComponent>(lander)->mode = OnFoot{};
        f.keepClear();
        CHECK(f.moveOf(hopper).x == doctest::Approx(1.f));
        CHECK(f.moveOf(lander).x == doctest::Approx(1.f));
    }
}

} // namespace pokemon_rpg
