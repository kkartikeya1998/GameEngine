#include "pokemon_rpg/ecs/npc/CreatureAISystem.h"

#include <cmath>
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/VelocityComponent.h"
#include "engine/ecs/components/DirectionComponent.h"
#include "engine/utility/Random.h"
#include "pokemon_rpg/ecs/movement/MovementStateComponent.h"
#include "pokemon_rpg/ecs/npc/WanderAIComponent.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"
#include "pokemon_rpg/ecs/npc/TileRestrictionComponent.h"
#include "pokemon_rpg/core/GameConfig.h"

namespace pokemon_rpg
{
using engine::Random;

namespace CreatureAISystem
{
namespace
{
    int toTile(float worldCoord, float tileSize)
    {
        return static_cast<int>(static_cast<int>(worldCoord) / tileSize);
    }

    // A random extra idle time in [0, IDLE_TIMER_MAX_ADD), in 1/100 s steps.
    float idleJitter(Random &random)
    {
        constexpr int steps = static_cast<int>(IDLE_TIMER_MAX_ADD * 100.f);
        return static_cast<float>(random.range(0, steps - 1)) / 100.f;
    }

    void stopAndEnterIdle(engine::VelocityComponent &vel, MovementStateComponent &moveState,
                                  WanderAIComponent &ai, float timer)
    {
        vel.vx = 0.f;
        vel.vy = 0.f;
        moveState.current = MovementState::Idle;
        ai.state = CreatureState::Idle;
        ai.stateTimer = timer;
        ai.movingElapsed = 0.f;
    }

    void pickNewTarget(engine::Registry &registry, const GameConfig &config, Random &random, engine::EntityID id,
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

    void updateOne(engine::Registry &registry, const GameConfig &config, Random &random, engine::EntityID id, float dt)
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
            // A hop in place: no z yet (H07), so it stands and plays idle.
            moveState.current = MovementState::Idle;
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
} // namespace

    void update(engine::Registry &registry, const GameConfig &config, Random &random, float dt)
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
