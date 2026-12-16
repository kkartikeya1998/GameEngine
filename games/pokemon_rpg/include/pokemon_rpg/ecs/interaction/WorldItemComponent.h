#pragma once
#include <string>

namespace pokemon_rpg
{
// Marks an entity as a ground item pickup. Its sprite and
// collider are components of their own in its prefab; this one only carries
// what's specific to the pickup.
struct WorldItemComponent {
    std::string itemId;
    int quantity = 1;

    WorldItemComponent() = default;
    WorldItemComponent(std::string itemId, int quantity)
        : itemId(std::move(itemId)), quantity(quantity) {}
};

} // namespace pokemon_rpg
