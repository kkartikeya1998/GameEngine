#include "pokemon_rpg/ecs/inventory/InventorySystem.h"
#include "pokemon_rpg/content/metadata/ItemMetadata.h"
#include "engine/logging/Logger.h"
#include <algorithm>

namespace pokemon_rpg
{
using engine::AssetDatabase;

int InventorySystem::addItem(InventoryComponent& inv, const AssetDatabase& assets,
                             const std::string& itemId, int quantity)
{
    LOG_INFO("Attempting to add item: " + itemId);
    const ItemMetadata* meta = assets.find<ItemMetadata>(itemId);
    int maxStack = meta ? meta->maxStack : 99;
    if (maxStack <= 0) {
        // Content guard: a stack size below 1 would never fill a stack and
        // loop forever. Systems keep no static state, so this warns on each
        // call rather than once; it isn't a per-frame path (S18 rejects such
        // items at load time).
        LOG_WARNING("InventorySystem: item '" + itemId + "' has maxStack " + std::to_string(maxStack) +
                    " — treating it as 1");
        maxStack = 1;
    }

    for (auto& stack : inv.items) {
        if (stack.itemId != itemId) continue;
        int room = maxStack - stack.quantity;
        int take = std::min(room, quantity);
        stack.quantity += take;
        quantity -= take;
        if (quantity == 0) return 0;
    }
    while (quantity > 0) {
        int take = std::min(maxStack, quantity);
        inv.items.push_back(ItemStack{itemId, take});
        quantity -= take;
    }
    return 0;
}

int InventorySystem::removeItem(InventoryComponent& inv, const std::string& itemId, int quantity) {
    int removed = 0;
    LOG_INFO("Attempting to remove item: " + itemId + ", quantity: " + std::to_string(quantity));
    for (auto it = inv.items.begin(); it != inv.items.end() && quantity > 0; ) {
        if (it->itemId != itemId) { ++it; continue; }
        int take = std::min(it->quantity, quantity);
        it->quantity -= take;
        quantity -= take;
        removed += take;
        it = (it->quantity == 0) ? inv.items.erase(it) : it + 1;
    }
    return removed;
}

bool InventorySystem::hasItem(const InventoryComponent& inv, const std::string& itemId) {
    return countItem(inv, itemId) > 0;
}

int InventorySystem::countItem(const InventoryComponent& inv, const std::string& itemId) {
    int total = 0;
    for (const auto& s : inv.items)
        if (s.itemId == itemId) total += s.quantity;
    return total;
}

} // namespace pokemon_rpg
