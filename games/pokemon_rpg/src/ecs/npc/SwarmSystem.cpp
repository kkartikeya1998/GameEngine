#include "pokemon_rpg/ecs/npc/SwarmSystem.h"

#include <algorithm>
#include <vector>

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/PositionComponent.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"
#include "pokemon_rpg/ecs/npc/SwarmComponent.h"
#include "pokemon_rpg/ecs/npc/WanderAIComponent.h"

namespace pokemon_rpg
{
using engine::EntityID;
using engine::NullEntity;
using engine::PositionComponent;
using engine::Registry;
using engine::Vec2f;

namespace SwarmSystem
{
    void update(Registry &registry)
    {
        // Writes the swarm's own component and reads others: each is safe.
        registry.each<SwarmComponent>([&registry](EntityID id, SwarmComponent &swarm)
        {
            std::erase_if(swarm.members, [&registry](EntityID member) { return !registry.alive(member); });
            if (swarm.leader == NullEntity)
                return;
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
            if (registry.has<CombatantComponent>(swarm.leader))
                return; // the others stay where they are, not at its heels
            if (const std::optional<Vec2f> place = placeOf(registry, swarm.leader))
                swarm.focus = clampToTerritory(registry, id, *place);
        });
    }

    std::optional<Vec2f> placeOf(const Registry &registry, EntityID id)
    {
        const auto *position = registry.get<PositionComponent>(id);
        if (!position)
            return std::nullopt;
        const auto *ai = registry.get<WanderAIComponent>(id);
        if (ai && ai->state == CreatureState::Moving && !registry.has<CombatantComponent>(id))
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
}

} // namespace pokemon_rpg
