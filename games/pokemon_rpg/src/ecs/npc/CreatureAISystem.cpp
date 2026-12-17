#include "pokemon_rpg/ecs/npc/CreatureAISystem.h"

#include <cmath>
#include <optional>
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/utility/Random.h"
#include "pokemon_rpg/ecs/actor/ActorIntentComponent.h"
#include "pokemon_rpg/ecs/actor/ActorRules.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"
#include "pokemon_rpg/ecs/movement/LocomotionComponent.h"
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

    void stopAndEnterIdle(ActorIntentComponent &intent, WanderAIComponent &ai, float timer)
    {
        intent.move = {0.f, 0.f};
        ai.state = CreatureState::Idle;
        ai.stateTimer = timer;
        ai.movingElapsed = 0.f;
    }

    // Whether a jump press would take off at once: ActorRules allows a jump
    // (not a flyer, D113) and VerticalMotion::takeOff's own condition holds:
    // it has an elevation, is grounded and out of its landing recovery. The
    // hop presses only then, so the press is used up by its take-off and
    // never kept in jumpBuffer for later.
    bool canHop(const engine::Registry &registry, engine::EntityID id)
    {
        const auto *elevation = registry.get<ElevationComponent>(id);
        return elevation && elevation->grounded() && elevation->recovery <= 0.f &&
               ActorRules::constraintsOf(registry, id).jumpAllowed;
    }

    // The mode a creature that may both walk and fly would change to: the
    // other one. None for a creature with one mode.
    std::optional<LocomotionKind> otherMode(const engine::Registry &registry, engine::EntityID id)
    {
        const auto *locomotion = registry.get<LocomotionComponent>(id);
        if (!locomotion || !locomotion->modes.has(LocomotionKind::OnFoot) ||
            !locomotion->modes.has(LocomotionKind::Flying))
            return std::nullopt;
        return kindOf(locomotion->mode) == LocomotionKind::Flying ? LocomotionKind::OnFoot : LocomotionKind::Flying;
    }

    void pickNewTarget(const engine::Registry &registry, const GameConfig &config, Random &random, engine::EntityID id,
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

    void updateOne(engine::Registry &registry, const GameConfig &config, Random &random, engine::EntityID id,
                   WanderAIComponent &ai, float dt)
    {
        const auto *posPtr = registry.get<engine::PositionComponent>(id);
        auto *intentPtr = registry.get<ActorIntentComponent>(id);
        if (!posPtr || !intentPtr)
            return;

        const auto &pos = *posPtr;
        auto &intent = *intentPtr;

        switch (ai.state)
        {
        case CreatureState::Idle:
        {
            intent.move = {0.f, 0.f};
            ai.stateTimer -= dt;
            if (ai.stateTimer <= 0.f)
            {
                if (const auto other = otherMode(registry, id);
                    other && random.chance(MODE_CHANGE_CHANCE_DENOMINATOR))
                {
                    intent.locomotion = *other; // AIMovement lands it or takes it off in this step
                    ai.stateTimer = IDLE_TIMER_MIN;
                }
                else if (random.chance(JUMP_CHANCE_DENOMINATOR))
                {
                    if (canHop(registry, id))
                    {
                        intent.jump = true; // AIMovement takes off with it in this step
                        ai.state = CreatureState::Jumping;
                    }
                    else
                        ai.stateTimer = IDLE_TIMER_MIN; // can't hop: idle again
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
                stopAndEnterIdle(intent, ai, IDLE_TIMER_MIN + idleJitter(random));
                break;
            }

            ai.movingElapsed += dt;
            if (ai.movingElapsed > MOVING_TIMEOUT)
            { // gave up trying — target unreachable
                stopAndEnterIdle(intent, ai, IDLE_AFTER_TIMEOUT);
                break;
            }

            intent.move = {toX / dist, toY / dist};

            // Speed, gait and facing aren't decided here: MovementSystem
            // (AIMovement, after this system) moves it at its speed and
            // writes its gait, and DirectionSystem turns the velocity into
            // facing later in the step.
            break;
        }
        case CreatureState::Jumping:
        {
            // A hop in place: no move, so it lands where it took off and
            // can't cross a low top. MovementSystem (AIMovement, after this
            // system) moves z; MovementAnimationSystem plays "jump" from
            // the elevation, not from MovementState.
            intent.move = {0.f, 0.f};
            // The step that pressed is still in Idle above, and its
            // AIMovement took off, so the hop is airborne by the first time
            // this runs.
            const auto *elevation = registry.get<ElevationComponent>(id);
            if (!elevation || elevation->grounded())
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
        registry.each<WanderAIComponent>([&](engine::EntityID id, WanderAIComponent &ai)
        {
            if (registry.has<CombatantComponent>(id))
                return; // BattleDirector stopped it; the battle AI moves it
            updateOne(registry, config, random, id, ai, dt);
        });
    }
} // namespace CreatureAISystem

} // namespace pokemon_rpg
