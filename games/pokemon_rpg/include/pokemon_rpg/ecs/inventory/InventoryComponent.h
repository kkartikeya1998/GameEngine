#pragma once
#include <string>
#include <vector>

namespace pokemon_rpg
{
// One stack of a single item type. No displayName — resolved from
// ItemMetadata via itemId at query/display time, so renaming an item
// in JSON doesn't require touching every inventory that holds it.
struct ItemStack {
    std::string itemId;
    int quantity = 0;
};

struct InventoryComponent {
    std::vector<ItemStack> items;
};

} // namespace pokemon_rpg
