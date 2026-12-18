#include "pokemon_rpg/ecs/npc/SwarmSystem.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/utility/Random.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"
#include "pokemon_rpg/ecs/battle/ReserveComponent.h"
#include "pokemon_rpg/ecs/movement/LocomotionComponent.h"
#include "pokemon_rpg/ecs/movement/LocomotionRules.h"
#include "pokemon_rpg/ecs/npc/CreatureAISystem.h"
#include "pokemon_rpg/ecs/npc/SwarmComponent.h"
#include "pokemon_rpg/ecs/npc/WanderAIComponent.h"

namespace pokemon_rpg
{
using engine::EntityID;
using engine::NullEntity;
using engine::PositionComponent;
using engine::Random;
using engine::Registry;
using engine::Vec2f;

namespace SwarmSystem
{
namespace
{
    // How a leaderless swarm starts: as its first member that can both walk and fly.
    std::optional<LocomotionKind> firstModeOf(const Registry &registry, const SwarmComponent &swarm)
    {
        for (const EntityID member : swarm.members)
        {
            const auto *locomotion = registry.get<LocomotionComponent>(member);
            if (locomotion && locomotion->modes.has(LocomotionKind::OnFoot) &&
                locomotion->modes.has(LocomotionKind::Flying))
                return LocomotionRules::goalOf(*locomotion);
        }
        return std::nullopt;
    }

    // In a battle, fighting or in reserve: the battle AI moves it.
    bool inBattle(const Registry &registry, EntityID id)
    {
        return registry.has<CombatantComponent>(id) || registry.has<ReserveComponent>(id);
    }

    // A swarm without a leader: rests at its focus, then goes on to the next.
    void updateLeaderless(const Registry &registry, const GameConfig &config, Random &random, EntityID id,
                          SwarmComponent &swarm, float dt)
    {
        if (swarm.members.empty())
            return; // also a led swarm of which nobody is left
        if (!swarm.rest)
        {
            swarm.rest = random.uniform(REST_MIN, REST_MAX); // it first gathers where it was placed
            swarm.mode = firstModeOf(registry, swarm);
        }
        *swarm.rest -= dt;
        if (*swarm.rest > 0.f)
            return;
        swarm.focus = tileInTerritory(registry, config, random, id, swarm.focus);
        swarm.rest = random.uniform(REST_MIN, REST_MAX);
        if (swarm.mode && random.chance(CreatureAISystem::MODE_CHANGE_CHANCE_DENOMINATOR))
            swarm.mode = *swarm.mode == LocomotionKind::Flying ? LocomotionKind::OnFoot : LocomotionKind::Flying;
    }
} // namespace

    void update(Registry &registry, const GameConfig &config, Random &random, float dt)
    {
        // Writes the swarm's own component and reads others: each is safe.
        registry.each<SwarmComponent>([&](EntityID id, SwarmComponent &swarm)
        {
            std::erase_if(swarm.members, [&registry](EntityID member) { return !registry.alive(member); });
            if (swarm.leader == NullEntity)
            {
                updateLeaderless(registry, config, random, id, swarm, dt);
                return;
            }
            if (!registry.alive(swarm.leader))
            {
                if (swarm.members.empty())
                {
                    swarm.leader = NullEntity; // nobody is left
                    return;
                }
                swarm.leader = swarm.members.front();
                swarm.members.erase(swarm.members.begin());
            }
            if (inBattle(registry, swarm.leader))
                return; // the others stay where they are, not at its heels
            if (const std::optional<Vec2f> place = placeOf(registry, swarm.leader))
                swarm.focus = clampToTerritory(registry, id, *place);
            if (const auto *locomotion = registry.get<LocomotionComponent>(swarm.leader))
                swarm.mode = LocomotionRules::goalOf(*locomotion);
        });
    }

    std::optional<Vec2f> placeOf(const Registry &registry, EntityID id)
    {
        const auto *position = registry.get<PositionComponent>(id);
        if (!position)
            return std::nullopt;
        const auto *ai = registry.get<WanderAIComponent>(id);
        if (ai && ai->state == CreatureState::Moving && !inBattle(registry, id))
            return Vec2f{ai->targetX, ai->targetY};
        return Vec2f{position->x, position->y};
    }

    Vec2f clampToTerritory(const Registry &registry, EntityID swarm, Vec2f point)
    {
        const auto *component = registry.get<SwarmComponent>(swarm);
        const auto *centre = registry.get<PositionComponent>(swarm);
        if (!component || !centre)
            return point;
        return {std::clamp(point.x, centre->x - component->roam.x, centre->x + component->roam.x),
                std::clamp(point.y, centre->y - component->roam.y, centre->y + component->roam.y)};
    }

    Vec2f tileInTerritory(const Registry &registry, const GameConfig &config, Random &random, EntityID swarm,
                          Vec2f from)
    {
        const float tileSize = config.tileSize;
        const int radius = static_cast<int>(CreatureAISystem::WANDER_RADIUS_TILES);
        for (int attempt = 0; attempt < CreatureAISystem::TARGET_TRIES; ++attempt)
        {
            const int tileX = static_cast<int>(from.x / tileSize) + random.range(-radius, radius);
            const int tileY = static_cast<int>(from.y / tileSize) + random.range(-radius, radius);
            const Vec2f tile{(static_cast<float>(tileX) + 0.5f) * tileSize,
                             (static_cast<float>(tileY) + 0.5f) * tileSize};
            const Vec2f inside = clampToTerritory(registry, swarm, tile);
            if (std::hypot(inside.x - tile.x, inside.y - tile.y) < 0.5f) // px: on the edge but for rounding
                return inside;
        }
        return clampToTerritory(registry, swarm, from);
    }
}

} // namespace pokemon_rpg
