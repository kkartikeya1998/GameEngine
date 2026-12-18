#include "pokemon_rpg/ecs/npc/SwarmQuery.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/PositionComponent.h"
#include "pokemon_rpg/ecs/health/HealthComponent.h"
#include "pokemon_rpg/ecs/npc/SwarmComponent.h"

namespace pokemon_rpg
{
using engine::EntityID;
using engine::PositionComponent;
using engine::Registry;
using engine::Vec2f;

namespace SwarmQuery
{
    std::optional<SwarmParty> partyOf(const Registry &registry, EntityID member, Vec2f near)
    {
        const auto canFight = [&registry](EntityID id) // false for a creature that is gone, too
        {
            const auto *health = registry.get<HealthComponent>(id);
            return health && health->currentHP > 0;
        };
        const auto distance = [&registry, near](EntityID id)
        {
            const auto *position = registry.get<PositionComponent>(id);
            return position ? std::hypot(position->x - near.x, position->y - near.y)
                            : std::numeric_limits<float>::infinity();
        };

        const auto *membership = registry.get<SwarmMemberComponent>(member);
        const auto *swarm = membership ? registry.get<SwarmComponent>(membership->swarm) : nullptr;
        if (!swarm || !swarm->fightAtOnce || !canFight(member))
            return std::nullopt;

        std::vector<std::pair<float, EntityID>> others;
        for (const EntityID id : swarm->members)
            if (id != member && canFight(id))
                others.emplace_back(distance(id), id);
        std::ranges::stable_sort(others, {}, &std::pair<float, EntityID>::first);

        SwarmParty party{{member}, *swarm->fightAtOnce};
        for (const auto &[_, id] : others)
            party.members.push_back(id);
        if (swarm->leader != member && canFight(swarm->leader))
            party.members.push_back(swarm->leader);
        return party;
    }
}

} // namespace pokemon_rpg
