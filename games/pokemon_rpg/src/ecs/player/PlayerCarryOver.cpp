#include "pokemon_rpg/ecs/player/PlayerCarryOver.h"

#include "engine/ecs/Registry.h"

namespace pokemon_rpg
{
using engine::EntityID;
using engine::Registry;

namespace
{
    template <typename T>
    std::optional<T> copyOf(const Registry &registry, EntityID id)
    {
        const T *component = registry.get<T>(id);
        return component ? std::optional<T>(*component) : std::nullopt;
    }
}

PlayerCarryOver takePlayerCarryOver(Registry &registry, EntityID player)
{
    PlayerCarryOver carry;
    if (const auto *inventory = registry.get<InventoryComponent>(player))
        carry.inventory = *inventory;
    if (const auto *health = registry.get<HealthComponent>(player))
        carry.health = *health;
    carry.creature = copyOf<CreatureComponent>(registry, player);
    carry.experience = copyOf<ExperienceComponent>(registry, player);
    carry.stats = copyOf<StatsComponent>(registry, player);
    return carry;
}

void applyPlayerCarryOver(Registry &registry, EntityID player, const PlayerCarryOver &carried)
{
    registry.add<InventoryComponent>(player, carried.inventory);
    registry.add<HealthComponent>(player, carried.health);
    if (carried.creature)
        registry.add<CreatureComponent>(player, *carried.creature);
    if (carried.experience)
        registry.add<ExperienceComponent>(player, *carried.experience);
    if (carried.stats)
        registry.add<StatsComponent>(player, *carried.stats);
}

} // namespace pokemon_rpg
