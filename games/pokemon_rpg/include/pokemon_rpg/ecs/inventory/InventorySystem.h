#pragma once
#include "pokemon_rpg/ecs/inventory/InventoryComponent.h"
#include "engine/assets/AssetDatabase.h"

namespace pokemon_rpg
{
// Stacking/capacity rules over a single InventoryComponent. Only
// InventoryService calls the mutating functions (D1); everything else goes
// through the service. Item use is InventoryService::use (effects: ItemEffectHandlers).
namespace InventorySystem {
    // Adds `quantity` of itemId, filling existing stacks up to
    // ItemMetadata::maxStack before opening a new stack. Returns the amount
    // that didn't fit: always 0, as the inventory has no capacity limit.
    // A maxStack <= 0 is treated as 1 (logged).
    int addItem(InventoryComponent& inv, const engine::AssetDatabase& assets,
                const std::string& itemId, int quantity);
    // Removes up to `quantity`, deleting emptied stacks. Returns amount
    // actually removed (may be less than requested).
    int removeItem(InventoryComponent& inv, const std::string& itemId, int quantity);
    bool hasItem(const InventoryComponent& inv, const std::string& itemId);
    int countItem(const InventoryComponent& inv, const std::string& itemId);
}

} // namespace pokemon_rpg
