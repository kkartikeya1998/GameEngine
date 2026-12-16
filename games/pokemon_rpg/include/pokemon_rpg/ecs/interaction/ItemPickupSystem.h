#pragma once
#include "engine/ecs/Registry.h"
#include "pokemon_rpg/ecs/inventory/ItemGrant.h"

namespace pokemon_rpg
{
namespace ItemPickupSystem {
    // Grants the world item's contents to `player` (through `grant`, i.e.
    // InventoryService::grant, which publishes ItemGranted), then destroys
    // `worldItem`. If the grant is refused, nothing changes. The caller
    // decides *when* this fires (overlap, interact key, etc).
    void pickup(engine::Registry& registry, const ItemGrantFn& grant, engine::EntityID player, engine::EntityID worldItem);
}

} // namespace pokemon_rpg
