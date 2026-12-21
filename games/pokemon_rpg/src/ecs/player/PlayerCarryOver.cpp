#include "pokemon_rpg/ecs/player/PlayerCarryOver.h"

#include "engine/ecs/Registry.h"
#include "pokemon_rpg/ecs/actor/ActionComponent.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"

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
    carry.moves = copyOf<MovesetComponent>(registry, player);
    carry.party = copyOf<PartyComponent>(registry, player);
    return carry;
}

void applyPlayerCarryOver(Registry &registry, EntityID player, const PlayerCarryOver &carried)
{
    registry.add<InventoryComponent>(player, carried.inventory);
    registry.add<HealthComponent>(player, carried.health);
    if (carried.creature)
    {
        registry.add<CreatureComponent>(player, *carried.creature);
        // A creature has an elevation (D83) and an action (D94). They aren't
        // carried: the player arrives grounded and Ready.
        if (!registry.has<ElevationComponent>(player))
            registry.add<ElevationComponent>(player);
        if (!registry.has<ActionComponent>(player))
            registry.add<ActionComponent>(player);
    }
    if (carried.experience)
        registry.add<ExperienceComponent>(player, *carried.experience);
    if (carried.stats)
        registry.add<StatsComponent>(player, *carried.stats);
    if (carried.moves)
        registry.add<MovesetComponent>(player, *carried.moves);
    if (carried.party)
        registry.add<PartyComponent>(player, *carried.party);
}

} // namespace pokemon_rpg
