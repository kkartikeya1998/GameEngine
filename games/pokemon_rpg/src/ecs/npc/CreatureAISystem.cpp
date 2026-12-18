#include "pokemon_rpg/ecs/npc/CreatureAISystem.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <optional>
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/utility/Random.h"
#include "pokemon_rpg/ecs/actor/ActorIntentComponent.h"
#include "pokemon_rpg/ecs/actor/ActorRules.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"
#include "pokemon_rpg/ecs/movement/FreeMovementComponent.h"
#include "pokemon_rpg/ecs/movement/LocomotionComponent.h"
#include "pokemon_rpg/ecs/movement/LocomotionRules.h"
#include "pokemon_rpg/ecs/npc/SwarmComponent.h"
#include "pokemon_rpg/ecs/npc/SwarmSystem.h"
#include "pokemon_rpg/ecs/npc/WanderAIComponent.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"
#include "pokemon_rpg/ecs/battle/ReserveComponent.h"
#include "pokemon_rpg/ecs/npc/TileRestrictionComponent.h"
#include "pokemon_rpg/core/GameConfig.h"

namespace pokemon_rpg
{
using engine::Random;
using engine::Vec2f;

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

        for (int attempt = 0; attempt < TARGET_TRIES; ++attempt)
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

    float distance(Vec2f a, Vec2f b)
    {
        return std::hypot(a.x - b.x, a.y - b.y);
    }

    // A creature's part in its swarm; `swarm` is null for one without.
    struct SwarmPart
    {
        const SwarmComponent *swarm = nullptr;
        engine::EntityID id{}; // the swarm's entity
        bool leads = false;
    };

    SwarmPart swarmPartOf(const engine::Registry &registry, engine::EntityID id)
    {
        const auto *member = registry.get<SwarmMemberComponent>(id);
        if (!member)
            return SwarmPart{};
        const auto *swarm = registry.get<SwarmComponent>(member->swarm);
        return SwarmPart{swarm, member->swarm, swarm && swarm->leader == id};
    }

    // Whether its swarm calls it: its place is too far from the focus or, for
    // the leader, outside the territory. A target picked below never is.
    bool isCalled(const engine::Registry &registry, const GameConfig &config, engine::EntityID id,
                  const SwarmPart &part)
    {
        if (!part.swarm)
            return false;
        const std::optional<Vec2f> place = SwarmSystem::placeOf(registry, id);
        if (!place)
            return false;
        const float slack = SWARM_SLACK_TILES * config.tileSize;
        if (part.leads)
            return distance(*place, SwarmSystem::clampToTerritory(registry, part.id, *place)) > slack;
        return distance(*place, part.swarm->focus) > part.swarm->spread + slack;
    }

    // The mode a member should ask for to travel as its swarm does (D124): none
    // when it does already or can't, for the leader, and without a swarm.
    std::optional<LocomotionKind> modeToJoin(const engine::Registry &registry, engine::EntityID id,
                                             const SwarmPart &part)
    {
        if (!part.swarm || part.leads || !part.swarm->mode)
            return std::nullopt;
        const LocomotionKind mode = *part.swarm->mode;
        const auto *locomotion = registry.get<LocomotionComponent>(id);
        if (!locomotion || !locomotion->modes.has(mode) || LocomotionRules::goalOf(*locomotion) == mode)
            return std::nullopt;
        return mode;
    }

    // The room around `point`: how far the nearest place of the swarm's other creatures is.
    float roomAt(const engine::Registry &registry, const SwarmComponent &swarm, engine::EntityID self, Vec2f point)
    {
        float room = std::numeric_limits<float>::infinity();
        const auto measure = [&](engine::EntityID other)
        {
            if (other == self)
                return;
            if (const std::optional<Vec2f> place = SwarmSystem::placeOf(registry, other))
                room = std::min(room, distance(point, *place));
        };
        measure(swarm.leader); // none has no place
        for (engine::EntityID member : swarm.members)
            measure(member);
        return room;
    }

    // A member's next target: a point around the focus with room for it.
    Vec2f memberTarget(const engine::Registry &registry, Random &random, engine::EntityID id, const SwarmPart &part)
    {
        const SwarmComponent &swarm = *part.swarm;
        Vec2f best = swarm.focus;
        float bestRoom = -1.f;
        for (int attempt = 0; attempt < TARGET_TRIES; ++attempt)
        {
            const float angle = random.uniform(0.f, 2.f * std::numbers::pi_v<float>);
            const float radius = swarm.spread * std::sqrt(random.uniform(0.f, 1.f)); // even over the disc
            // The focus is in the territory, so a point pulled into it comes no further from the focus.
            const Vec2f point = SwarmSystem::clampToTerritory(
                registry, part.id, swarm.focus + Vec2f{std::cos(angle), std::sin(angle)} * radius);
            const float room = roomAt(registry, swarm, id, point);
            if (room >= swarm.spacing)
                return point;
            if (room > bestRoom)
            {
                best = point;
                bestRoom = room;
            }
        }
        return best;
    }

    // Picks the creature's next target and sets off.
    void startWalk(const engine::Registry &registry, const GameConfig &config, Random &random, engine::EntityID id,
                   const SwarmPart &part, WanderAIComponent &ai, const engine::PositionComponent &pos)
    {
        ai.giveUpAfter.reset();
        if (part.swarm)
        {
            const Vec2f from{pos.x, pos.y};
            // The leader goes to a tile near it, as any wanderer, but in the territory.
            const Vec2f target = part.leads ? SwarmSystem::tileInTerritory(registry, config, random, part.id, from)
                                            : memberTarget(registry, random, id, part);
            ai.targetX = target.x;
            ai.targetY = target.y;
            if (const auto *movement = registry.get<FreeMovementComponent>(id); movement && movement->speed > 0.f)
                ai.giveUpAfter = distance(from, target) / movement->speed * SWARM_WALK_FACTOR + SWARM_WALK_EXTRA;
        }
        else
            pickNewTarget(registry, config, random, id, ai, pos);
        ai.movingElapsed = 0.f;
        ai.state = CreatureState::Moving;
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
        const SwarmPart part = swarmPartOf(registry, id);
        const std::optional<LocomotionKind> join = modeToJoin(registry, id, part);

        switch (ai.state)
        {
        case CreatureState::Idle:
        {
            intent.move = {0.f, 0.f};
            const bool called = isCalled(registry, config, id, part);
            if ((called || join) && ai.stateTimer > SWARM_CALL_DELAY)
                ai.stateTimer = random.uniform(0.f, SWARM_CALL_DELAY);
            ai.stateTimer -= dt;
            if (ai.stateTimer <= 0.f)
            {
                const bool follows = part.swarm && !part.leads; // its swarm decides its mode
                if (called)
                {
                    if (join == LocomotionKind::Flying)
                        intent.locomotion = join; // it lands only once it is there
                    startWalk(registry, config, random, id, part, ai, pos);
                }
                else if (join)
                {
                    intent.locomotion = join;
                    ai.stateTimer = IDLE_TIMER_MIN;
                }
                else if (const auto other = follows ? std::nullopt : otherMode(registry, id);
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
                    startWalk(registry, config, random, id, part, ai, pos);
            }
            break;
        }
        case CreatureState::Moving:
        {
            if (isCalled(registry, config, id, part)) // the swarm has gone on: turn to it
                startWalk(registry, config, random, id, part, ai, pos);
            if (join == LocomotionKind::Flying)
                intent.locomotion = join; // it takes off as it walks, and lands only when it stands

            float toX = ai.targetX - pos.x;
            float toY = ai.targetY - pos.y;
            float dist = std::sqrt(toX * toX + toY * toY);

            if (dist < ARRIVE_THRESHOLD)
            {
                stopAndEnterIdle(intent, ai, IDLE_TIMER_MIN + idleJitter(random));
                break;
            }

            ai.movingElapsed += dt;
            if (ai.movingElapsed > ai.giveUpAfter.value_or(MOVING_TIMEOUT))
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
            if (registry.has<CombatantComponent>(id) || registry.has<ReserveComponent>(id))
                return; // in a battle: the battle AI moves it
            updateOne(registry, config, random, id, ai, dt);
        });
    }
} // namespace CreatureAISystem

} // namespace pokemon_rpg
