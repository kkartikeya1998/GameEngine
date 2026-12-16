#pragma once

#include <cmath>
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/VelocityComponent.h"
#include "engine/ecs/components/DirectionComponent.h"
#include "pokemon_rpg/ecs/movement/MovementStateComponent.h"
#include "pokemon_rpg/ecs/npc/WanderAIComponent.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"
#include "pokemon_rpg/ecs/npc/TileRestrictionComponent.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/core/Random.h"

namespace pokemon_rpg
{
// Wandering AI for creatures. A pure system: every random choice comes from
// the injected Random, so the same seed gives the same wander path. A
// combatant (CombatantComponent, in a battle) doesn't wander: its state is
// kept as it was and resumes when the battle ends.
namespace CreatureAISystem
{
    constexpr float WANDER_RADIUS_TILES = 2.f;
    constexpr float ARRIVE_THRESHOLD = 2.f;
    constexpr float MOVING_TIMEOUT = 2.f;
    constexpr float JUMP_DURATION = 0.6f;
    constexpr float IDLE_TIMER_MIN = 2.f;
    constexpr float IDLE_TIMER_MAX_ADD = 2.f;
    constexpr float IDLE_AFTER_TIMEOUT = 0.5f;
    constexpr int JUMP_CHANCE_DENOMINATOR = 5;

    inline int toTile(float worldCoord, float tileSize)
    {
        return static_cast<int>(static_cast<int>(worldCoord) / tileSize);
    }

    // A random extra idle time in [0, IDLE_TIMER_MAX_ADD), in 1/100 s steps.
    inline float idleJitter(Random &random)
    {
        constexpr int steps = static_cast<int>(IDLE_TIMER_MAX_ADD * 100.f);
        return static_cast<float>(random.range(0, steps - 1)) / 100.f;
    }

    inline void stopAndEnterIdle(engine::VelocityComponent &vel, MovementStateComponent &moveState,
                                  WanderAIComponent &ai, float timer)
    {
        vel.vx = 0.f;
        vel.vy = 0.f;
        moveState.current = MovementState::Idle;
        ai.state = CreatureState::Idle;
        ai.stateTimer = timer;
        ai.movingElapsed = 0.f;
    }

    inline void pickNewTarget(engine::Registry &registry, const GameConfig &config, Random &random, engine::EntityID id,
                              WanderAIComponent &ai, const engine::PositionComponent &pos)
    {
        const float tileSize = config.tileSize;
        const int radius = static_cast<int>(WANDER_RADIUS_TILES);
        int baseTileX = toTile(pos.x, tileSize);
        int baseTileY = toTile(pos.y, tileSize);
        const auto *restriction = registry.get<TileRestrictionComponent>(id);

        for (int attempt = 0; attempt < 8; ++attempt)
        {
            int dx = random.range(-radius, radius);
            int dy = random.range(-radius, radius);
            int candTileX = baseTileX + dx;
            int candTileY = baseTileY + dy;

            if (restriction && !restriction->isAllowed(candTileX, candTileY))
                continue;

            ai.targetX = (candTileX + 0.5f) * tileSize;
            ai.targetY = (candTileY + 0.5f) * tileSize;
            return;
        }
        ai.targetX = pos.x; // no valid tile after 8 tries — stay put, retry next Idle cycle
        ai.targetY = pos.y;
    }

    inline void updateOne(engine::Registry &registry, const GameConfig &config, Random &random, engine::EntityID id, float dt)
    {
        auto *posPtr = registry.get<engine::PositionComponent>(id);
        auto *velPtr = registry.get<engine::VelocityComponent>(id);
        auto *dirPtr = registry.get<engine::DirectionComponent>(id);
        auto *moveStatePtr = registry.get<MovementStateComponent>(id);
        auto *aiPtr = registry.get<WanderAIComponent>(id);

        if (!posPtr || !velPtr || !dirPtr || !moveStatePtr || !aiPtr)
            return;

        auto &pos = *posPtr;
        auto &vel = *velPtr;
        auto &moveState = *moveStatePtr;
        auto &ai = *aiPtr;
        (void)dirPtr; // presence-checked above; DirectionSystem writes facing, not this system

        switch (ai.state)
        {
        case CreatureState::Idle:
        {
            vel.vx = 0.f;
            vel.vy = 0.f;
            moveState.current = MovementState::Idle;
            ai.stateTimer -= dt;
            if (ai.stateTimer <= 0.f)
            {
                if (random.chance(JUMP_CHANCE_DENOMINATOR))
                {
                    ai.state = CreatureState::Jumping;
                    ai.stateTimer = JUMP_DURATION;
                }
                else
                {
                    pickNewTarget(registry, config, random, id, ai, pos);
                    ai.state = CreatureState::Moving;
                }
            }
            break;
        }
        case CreatureState::Moving:
        {
            float toX = ai.targetX - pos.x;
            float toY = ai.targetY - pos.y;
            float dist = std::sqrt(toX * toX + toY * toY);

            if (dist < ARRIVE_THRESHOLD)
            {
                stopAndEnterIdle(vel, moveState, ai, IDLE_TIMER_MIN + idleJitter(random));
                break;
            }

            ai.movingElapsed += dt;
            if (ai.movingElapsed > MOVING_TIMEOUT)
            { // gave up trying — target unreachable
                stopAndEnterIdle(vel, moveState, ai, IDLE_AFTER_TIMEOUT);
                break;
            }

            vel.vx = (toX / dist) * ai.wanderSpeed;
            vel.vy = (toY / dist) * ai.wanderSpeed;
            moveState.current = MovementState::Walking;

            // Facing isn't decided here: DirectionSystem::update resolves
            // the 8-way facing from vel.vx/vel.vy for every entity with a
            // DirectionComponent. It runs after this system in each fixed
            // step (SessionSchedule.cpp), so it sees the velocity set above.
            break;
        }
        case CreatureState::Jumping:
        {
            vel.vx = 0.f;
            vel.vy = 0.f;
            moveState.current = MovementState::Jumping;
            ai.stateTimer -= dt;
            if (ai.stateTimer <= 0.f)
            {
                ai.state = CreatureState::Idle;
                ai.stateTimer = IDLE_TIMER_MIN;
            }
            break;
        }
        }
    }

    inline void update(engine::Registry &registry, const GameConfig &config, Random &random, float dt)
    {
        // updateOne reads and writes components only (no add/remove/destroy).
        registry.each<WanderAIComponent>([&](engine::EntityID id, const WanderAIComponent &)
        {
            if (registry.has<CombatantComponent>(id))
                return; // BattleDirector stopped it; the battle AI moves it
            updateOne(registry, config, random, id, dt);
        });
    }

} // namespace CreatureAISystem

} // namespace pokemon_rpg
