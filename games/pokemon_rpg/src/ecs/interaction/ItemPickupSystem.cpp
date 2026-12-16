#include "pokemon_rpg/ecs/interaction/ItemPickupSystem.h"
#include "pokemon_rpg/ecs/interaction/WorldItemComponent.h"

namespace pokemon_rpg
{
using engine::EntityID;
using engine::Registry;

void ItemPickupSystem::pickup(Registry& registry, const ItemGrantFn& grant, EntityID player, EntityID worldItem) {
    const auto* item = registry.get<WorldItemComponent>(worldItem);
    if (!item) return;

    // Copied first: don't hold a component pointer across a call into
    // other code.
    const std::string itemId = item->itemId;
    const int quantity = item->quantity;
    if (grant(player, itemId, quantity))
        registry.destroy(worldItem);
}

} // namespace pokemon_rpg
