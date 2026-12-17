// Tests for CreatureAISystem (pokemon_rpg/ecs/npc/CreatureAISystem.h). Every random
// choice comes from the injected Random (S05). Most tests assert properties
// that hold for any sequence; "the same seed gives the same wander path"
// checks determinism.
#include <doctest/doctest.h>

#include <cmath>
#include <cstdint>
#include <vector>

#include "pokemon_rpg/ecs/npc/CreatureAISystem.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/DirectionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/VelocityComponent.h"
#include "engine/utility/Random.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"
#include "pokemon_rpg/ecs/movement/MovementStateComponent.h"
#include "pokemon_rpg/ecs/npc/TileRestrictionComponent.h"
#include "pokemon_rpg/ecs/npc/WanderAIComponent.h"

namespace pokemon_rpg
{
using engine::DirectionComponent;
using engine::EntityID;
using engine::PositionComponent;
using engine::Random;
using engine::Registry;
using engine::VelocityComponent;

namespace
{
    const GameConfig kConfig{};
    const float T = kConfig.tileSize;

    EntityID spawnCreature(Registry &registry, float x, float y)
    {
        EntityID id = registry.create();
        registry.add<PositionComponent>(id, x, y);
        registry.add<VelocityComponent>(id, 5.f, 5.f);
        registry.add<DirectionComponent>(id);
        registry.add<MovementStateComponent>(id);
        registry.add<WanderAIComponent>(id).wanderSpeed = 60.f;
        return id;
    }

    struct PathPoint
    {
        CreatureState state;
        float x, y, targetX, targetY;

        bool operator==(const PathPoint &) const = default;
    };

    // Runs one creature for `frames` frames of 0.1 s with its own Random, moving
    // it by its velocity (what VelocityIntegrationSystem does), and records
    // its state, position and target each frame.
    std::vector<PathPoint> wanderPath(std::uint32_t seed, int frames)
    {
        Random random{seed};
        Registry registry;
        EntityID id = spawnCreature(registry, 5 * T + T * 0.5f, 5 * T + T * 0.5f);

        std::vector<PathPoint> path;
        for (int frame = 0; frame < frames; ++frame)
        {
            CreatureAISystem::update(registry, kConfig, random, 0.1f);
            auto &pos = *registry.get<PositionComponent>(id);
            const auto &vel = *registry.get<VelocityComponent>(id);
            pos.x += vel.vx * 0.1f;
            pos.y += vel.vy * 0.1f;
            const auto &ai = *registry.get<WanderAIComponent>(id);
            path.push_back({ai.state, pos.x, pos.y, ai.targetX, ai.targetY});
        }
        return path;
    }

    bool isTileCentre(float v) { return std::fmod(v - T * 0.5f, T) == 0.f; }
}

TEST_SUITE("CreatureAISystem")
{
    TEST_CASE("Idle with time left stops the creature and counts down")
    {
        Random random{1}; // unused by this path
        Registry registry;
        EntityID id = spawnCreature(registry, 0.f, 0.f);
        registry.get<WanderAIComponent>(id)->stateTimer = 1.f;

        CreatureAISystem::update(registry, kConfig, random, 0.25f);

        auto &ai = *registry.get<WanderAIComponent>(id);
        CHECK(ai.state == CreatureState::Idle);
        CHECK(ai.stateTimer == doctest::Approx(0.75f));
        CHECK(registry.get<VelocityComponent>(id)->vx == 0.f);
        CHECK(registry.get<VelocityComponent>(id)->vy == 0.f);
        CHECK(registry.get<MovementStateComponent>(id)->current == MovementState::Idle);
    }

    TEST_CASE("Idle expiry either jumps or picks a tile-centre target within the wander radius")
    {
        Random random{1234};
        bool sawJump = false;
        bool sawMove = false;

        for (int trial = 0; trial < 200; ++trial)
        {
            Registry registry;
            const float x = 5 * T + T * 0.5f;
            const float y = 5 * T + T * 0.5f;
            EntityID id = spawnCreature(registry, x, y);

            CreatureAISystem::update(registry, kConfig, random, 0.1f); // timer starts at 0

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
        Random random{99};
        for (int trial = 0; trial < 50; ++trial)
        {
            Registry registry;
            EntityID id = spawnCreature(registry, 10.f, 20.f);
            registry.add<TileRestrictionComponent>(id, std::unordered_set<TileCoord, TileCoordHash>{{50, 50}});

            CreatureAISystem::update(registry, kConfig, random, 0.1f);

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
        Random random{1}; // unused by this path
        Registry registry;
        EntityID id = spawnCreature(registry, 0.f, 0.f);
        auto &ai = *registry.get<WanderAIComponent>(id);
        ai.state = CreatureState::Moving;
        ai.targetX = 100.f;
        ai.targetY = 0.f;
        ai.wanderSpeed = 60.f;

        CreatureAISystem::update(registry, kConfig, random, 0.1f);

        CHECK(registry.get<VelocityComponent>(id)->vx == doctest::Approx(60.f));
        CHECK(registry.get<VelocityComponent>(id)->vy == doctest::Approx(0.f));
        CHECK(registry.get<MovementStateComponent>(id)->current == MovementState::Walking);
        CHECK(ai.state == CreatureState::Moving);
        CHECK(ai.movingElapsed == doctest::Approx(0.1f));
    }

    TEST_CASE("Moving within the arrive threshold stops and idles for 2 to 4 seconds")
    {
        Random random{7};
        Registry registry;
        EntityID id = spawnCreature(registry, 0.f, 0.f);
        auto &ai = *registry.get<WanderAIComponent>(id);
        ai.state = CreatureState::Moving;
        ai.targetX = 1.f;
        ai.targetY = 0.f;
        ai.movingElapsed = 1.f;

        CreatureAISystem::update(registry, kConfig, random, 0.1f);

        CHECK(ai.state == CreatureState::Idle);
        CHECK(ai.stateTimer >= CreatureAISystem::IDLE_TIMER_MIN);
        CHECK(ai.stateTimer < CreatureAISystem::IDLE_TIMER_MIN + CreatureAISystem::IDLE_TIMER_MAX_ADD);
        CHECK(ai.movingElapsed == 0.f);
        CHECK(registry.get<VelocityComponent>(id)->vx == 0.f);
        CHECK(registry.get<MovementStateComponent>(id)->current == MovementState::Idle);
    }

    TEST_CASE("Moving for longer than the timeout gives up and idles briefly")
    {
        Random random{1}; // unused by this path
        Registry registry;
        EntityID id = spawnCreature(registry, 0.f, 0.f);
        auto &ai = *registry.get<WanderAIComponent>(id);
        ai.state = CreatureState::Moving;
        ai.targetX = 1000.f;
        ai.movingElapsed = CreatureAISystem::MOVING_TIMEOUT - 0.05f;

        CreatureAISystem::update(registry, kConfig, random, 0.1f);

        CHECK(ai.state == CreatureState::Idle);
        CHECK(ai.stateTimer == doctest::Approx(CreatureAISystem::IDLE_AFTER_TIMEOUT));
        CHECK(registry.get<VelocityComponent>(id)->vx == 0.f);
    }

    TEST_CASE("Jumping holds still (standing idle), then returns to Idle with the minimum idle timer")
    {
        Random random{1}; // unused by this path
        Registry registry;
        EntityID id = spawnCreature(registry, 0.f, 0.f);
        auto &ai = *registry.get<WanderAIComponent>(id);
        ai.state = CreatureState::Jumping;
        ai.stateTimer = 0.3f;

        CreatureAISystem::update(registry, kConfig, random, 0.1f);
        CHECK(ai.state == CreatureState::Jumping);
        CHECK(registry.get<MovementStateComponent>(id)->current == MovementState::Idle);
        CHECK(registry.get<VelocityComponent>(id)->vx == 0.f);

        CreatureAISystem::update(registry, kConfig, random, 0.25f);
        CHECK(ai.state == CreatureState::Idle);
        CHECK(ai.stateTimer == doctest::Approx(CreatureAISystem::IDLE_TIMER_MIN));
    }

    TEST_CASE("an entity missing a required component is skipped")
    {
        Random random{1}; // unused by this path
        Registry registry;
        EntityID id = registry.create();
        registry.add<WanderAIComponent>(id);
        registry.add<PositionComponent>(id, 0.f, 0.f);

        CreatureAISystem::update(registry, kConfig, random, 1.f);

        CHECK(registry.get<WanderAIComponent>(id)->state == CreatureState::Idle);
        CHECK(registry.get<WanderAIComponent>(id)->stateTimer == 0.f);
    }

    TEST_CASE("a combatant does not wander: its velocity and wander state are left as they are")
    {
        Random random{1};
        Registry registry;
        EntityID id = spawnCreature(registry, 5 * T, 5 * T);
        auto &ai = *registry.get<WanderAIComponent>(id);
        ai.state = CreatureState::Idle;
        ai.stateTimer = 0.1f; // would expire in this update
        registry.add<CombatantComponent>(id).side = BattleSide::Opponent;

        CreatureAISystem::update(registry, kConfig, random, 1.f);

        CHECK(registry.get<WanderAIComponent>(id)->state == CreatureState::Idle);
        CHECK(registry.get<WanderAIComponent>(id)->stateTimer == doctest::Approx(0.1f));
        CHECK(registry.get<VelocityComponent>(id)->vx == 5.f); // what spawnCreature set: untouched

        registry.remove<CombatantComponent>(id); // the battle ended
        CreatureAISystem::update(registry, kConfig, random, 1.f);
        CHECK(registry.get<WanderAIComponent>(id)->state != CreatureState::Idle); // wanders again
    }

    TEST_CASE("the same seed gives the same wander path")
    {
        const std::vector<PathPoint> first = wanderPath(42, 600); // 60 s: many Idle/Moving/Jumping cycles
        const std::vector<PathPoint> second = wanderPath(42, 600);
        CHECK(first == second);

        // The path really wanders: it leaves the spawn point and changes target.
        bool moved = false;
        bool retargeted = false;
        for (const PathPoint &p : first)
        {
            moved = moved || p.x != first.front().x || p.y != first.front().y;
            retargeted = retargeted || p.targetX != first.front().targetX || p.targetY != first.front().targetY;
        }
        CHECK(moved);
        CHECK(retargeted);

        // And the seed matters (true for these two seeds; any two could collide).
        CHECK(wanderPath(7, 600) != first);
    }

    TEST_CASE("wander targets use the injected tile size")
    {
        GameConfig config;
        config.tileSize = 32.f;
        Random random{3};
        for (int trial = 0; trial < 50; ++trial)
        {
            Registry registry;
            EntityID id = spawnCreature(registry, 10 * 32.f + 16.f, 10 * 32.f + 16.f);
            CreatureAISystem::update(registry, config, random, 0.1f);

            const auto &ai = *registry.get<WanderAIComponent>(id);
            if (ai.state != CreatureState::Moving)
                continue;
            CHECK(std::fmod(ai.targetX - 16.f, 32.f) == 0.f);
            CHECK(std::fmod(ai.targetY - 16.f, 32.f) == 0.f);
            CHECK(std::abs(ai.targetX - (10 * 32.f + 16.f)) <= CreatureAISystem::WANDER_RADIUS_TILES * 32.f);
            CHECK(std::abs(ai.targetY - (10 * 32.f + 16.f)) <= CreatureAISystem::WANDER_RADIUS_TILES * 32.f);
        }
    }
}

} // namespace pokemon_rpg
