// Characterization tests for CreatureAISystem (game/ecs/npc/CreatureAISystem.h).
// The system calls std::rand (S05 injects Random). Tests seed it, and assert
// only properties that hold for any rand() sequence.
#include <doctest/doctest.h>

#include <cmath>
#include <cstdlib>

#include "game/ecs/npc/CreatureAISystem.h"

namespace
{
    constexpr float T = GameConstants::TILE_SIZE;

    EntityID spawnCreature(Registry &registry, float x, float y)
    {
        EntityID id = registry.create();
        registry.add<PositionComponent>(id, x, y);
        registry.add<VelocityComponent>(id, 5.f, 5.f);
        registry.add<DirectionComponent>(id);
        registry.add<MovementStateComponent>(id);
        registry.add<WanderAIComponent>(id);
        return id;
    }

    bool isTileCentre(float v) { return std::fmod(v - T * 0.5f, T) == 0.f; }
}

TEST_SUITE("CreatureAISystem")
{
    TEST_CASE("Idle with time left stops the creature and counts down")
    {
        Registry registry;
        EntityID id = spawnCreature(registry, 0.f, 0.f);
        registry.get<WanderAIComponent>(id)->stateTimer = 1.f;

        CreatureAISystem::update(registry, 0.25f);

        auto &ai = *registry.get<WanderAIComponent>(id);
        CHECK(ai.state == CreatureState::Idle);
        CHECK(ai.stateTimer == doctest::Approx(0.75f));
        CHECK(registry.get<VelocityComponent>(id)->vx == 0.f);
        CHECK(registry.get<VelocityComponent>(id)->vy == 0.f);
        CHECK(registry.get<MovementStateComponent>(id)->current == MovementState::Idle);
    }

    TEST_CASE("Idle expiry either jumps or picks a tile-centre target within the wander radius")
    {
        std::srand(1234);
        bool sawJump = false;
        bool sawMove = false;

        for (int trial = 0; trial < 200; ++trial)
        {
            Registry registry;
            const float x = 5 * T + T * 0.5f;
            const float y = 5 * T + T * 0.5f;
            EntityID id = spawnCreature(registry, x, y);

            CreatureAISystem::update(registry, 0.1f); // timer starts at 0

            auto &ai = *registry.get<WanderAIComponent>(id);
            if (ai.state == CreatureState::Jumping)
            {
                sawJump = true;
                CHECK(ai.stateTimer == doctest::Approx(CreatureAISystem::JUMP_DURATION));
            }
            else
            {
                REQUIRE(ai.state == CreatureState::Moving);
                sawMove = true;
                CHECK(isTileCentre(ai.targetX));
                CHECK(isTileCentre(ai.targetY));
                CHECK(std::abs(ai.targetX - x) <= CreatureAISystem::WANDER_RADIUS_TILES * T);
                CHECK(std::abs(ai.targetY - y) <= CreatureAISystem::WANDER_RADIUS_TILES * T);
            }
        }

        CHECK(sawJump);
        CHECK(sawMove);
    }

    TEST_CASE("a tile restriction with no reachable tile keeps the target on the creature")
    {
        std::srand(99);
        for (int trial = 0; trial < 50; ++trial)
        {
            Registry registry;
            EntityID id = spawnCreature(registry, 10.f, 20.f);
            registry.add<TileRestrictionComponent>(id, std::unordered_set<TileCoord, TileCoordHash>{{50, 50}});

            CreatureAISystem::update(registry, 0.1f);

            auto &ai = *registry.get<WanderAIComponent>(id);
            if (ai.state == CreatureState::Moving)
            {
                CHECK(ai.targetX == 10.f);
                CHECK(ai.targetY == 20.f);
            }
        }
    }

    TEST_CASE("Moving steers toward the target at wanderSpeed and walks")
    {
        Registry registry;
        EntityID id = spawnCreature(registry, 0.f, 0.f);
        auto &ai = *registry.get<WanderAIComponent>(id);
        ai.state = CreatureState::Moving;
        ai.targetX = 100.f;
        ai.targetY = 0.f;
        ai.wanderSpeed = 60.f;

        CreatureAISystem::update(registry, 0.1f);

        CHECK(registry.get<VelocityComponent>(id)->vx == doctest::Approx(60.f));
        CHECK(registry.get<VelocityComponent>(id)->vy == doctest::Approx(0.f));
        CHECK(registry.get<MovementStateComponent>(id)->current == MovementState::Walking);
        CHECK(ai.state == CreatureState::Moving);
        CHECK(ai.movingElapsed == doctest::Approx(0.1f));
    }

    TEST_CASE("Moving within the arrive threshold stops and idles for 2 to 4 seconds")
    {
        std::srand(7);
        Registry registry;
        EntityID id = spawnCreature(registry, 0.f, 0.f);
        auto &ai = *registry.get<WanderAIComponent>(id);
        ai.state = CreatureState::Moving;
        ai.targetX = 1.f;
        ai.targetY = 0.f;
        ai.movingElapsed = 1.f;

        CreatureAISystem::update(registry, 0.1f);

        CHECK(ai.state == CreatureState::Idle);
        CHECK(ai.stateTimer >= CreatureAISystem::IDLE_TIMER_MIN);
        CHECK(ai.stateTimer < CreatureAISystem::IDLE_TIMER_MIN + 2.f);
        CHECK(ai.movingElapsed == 0.f);
        CHECK(registry.get<VelocityComponent>(id)->vx == 0.f);
        CHECK(registry.get<MovementStateComponent>(id)->current == MovementState::Idle);
    }

    TEST_CASE("Moving for longer than the timeout gives up and idles briefly")
    {
        Registry registry;
        EntityID id = spawnCreature(registry, 0.f, 0.f);
        auto &ai = *registry.get<WanderAIComponent>(id);
        ai.state = CreatureState::Moving;
        ai.targetX = 1000.f;
        ai.movingElapsed = CreatureAISystem::MOVING_TIMEOUT - 0.05f;

        CreatureAISystem::update(registry, 0.1f);

        CHECK(ai.state == CreatureState::Idle);
        CHECK(ai.stateTimer == doctest::Approx(CreatureAISystem::IDLE_AFTER_TIMEOUT));
        CHECK(registry.get<VelocityComponent>(id)->vx == 0.f);
    }

    TEST_CASE("Jumping holds still, then returns to Idle with the minimum idle timer")
    {
        Registry registry;
        EntityID id = spawnCreature(registry, 0.f, 0.f);
        auto &ai = *registry.get<WanderAIComponent>(id);
        ai.state = CreatureState::Jumping;
        ai.stateTimer = 0.3f;

        CreatureAISystem::update(registry, 0.1f);
        CHECK(ai.state == CreatureState::Jumping);
        CHECK(registry.get<MovementStateComponent>(id)->current == MovementState::Jumping);
        CHECK(registry.get<VelocityComponent>(id)->vx == 0.f);

        CreatureAISystem::update(registry, 0.25f);
        CHECK(ai.state == CreatureState::Idle);
        CHECK(ai.stateTimer == doctest::Approx(CreatureAISystem::IDLE_TIMER_MIN));
    }

    TEST_CASE("an entity missing a required component is skipped")
    {
        Registry registry;
        EntityID id = registry.create();
        registry.add<WanderAIComponent>(id);
        registry.add<PositionComponent>(id, 0.f, 0.f);

        CreatureAISystem::update(registry, 1.f);

        CHECK(registry.get<WanderAIComponent>(id)->state == CreatureState::Idle);
        CHECK(registry.get<WanderAIComponent>(id)->stateTimer == 0.f);
    }
}
