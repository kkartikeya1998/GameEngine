#pragma once

#include "engine/ecs/EntityID.h"
#include "game/ecs/inventory/InventoryComponent.h"
#include "game/ecs/health/HealthComponent.h"

class Registry;

// The player state that survives a map change (D23): taken from the old
// player before the registry is cleared, given to the new one once it spawned.
struct PlayerCarryOver
{
    InventoryComponent inventory;
    HealthComponent health;
};

// Copies the carried state of `player`. Components it lacks stay default.
PlayerCarryOver takePlayerCarryOver(Registry &registry, EntityID player);

// Replaces the inventory and health of `player` with the carried ones.
void applyPlayerCarryOver(Registry &registry, EntityID player, const PlayerCarryOver &carried);
