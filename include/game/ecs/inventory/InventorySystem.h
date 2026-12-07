#pragma once
#include "game/ecs/inventory/InventoryComponent.h"
#include "engine/assets/AssetDatabase.h"
// Stacking/capacity rules over a single InventoryComponent. Only
// InventoryService calls the mutating functions (D1); everything else goes
// through the service. Item behaviour (healing) lives in InventoryService::use.
namespace InventorySystem {
    // Adds `quantity` of itemId, filling existing stacks up to
    // ItemMetadata::maxStack before opening a new stack. Returns the amount
    // that didn't fit (0 if everything was added) — caller decides what to
    // do with overflow (drop it, block pickup, etc). A maxStack <= 0 is
    // treated as 1 (logged).
    int addItem(InventoryComponent& inv, const AssetDatabase& assets,
                const std::string& itemId, int quantity);
    // Removes up to `quantity`, deleting emptied stacks. Returns amount
    // actually removed (may be less than requested).
    int removeItem(InventoryComponent& inv, const std::string& itemId, int quantity);
    bool hasItem(const InventoryComponent& inv, const std::string& itemId);
    int countItem(const InventoryComponent& inv, const std::string& itemId);
}