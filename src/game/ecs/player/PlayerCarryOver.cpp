#include "game/ecs/player/PlayerCarryOver.h"

#include "engine/ecs/Registry.h"

PlayerCarryOver takePlayerCarryOver(Registry &registry, EntityID player)
{
    PlayerCarryOver carry;
    if (const auto *inventory = registry.get<InventoryComponent>(player))
        carry.inventory = *inventory;
    if (const auto *health = registry.get<HealthComponent>(player))
        carry.health = *health;
    return carry;
}

void applyPlayerCarryOver(Registry &registry, EntityID player, const PlayerCarryOver &carried)
{
    registry.add<InventoryComponent>(player, carried.inventory);
    registry.add<HealthComponent>(player, carried.health);
}
