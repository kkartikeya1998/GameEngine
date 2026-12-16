#pragma once
#include <memory>
#include <string>
#include <vector>
#include "engine/assets/JsonReader.h"
#include "engine/assets/metadata/AssetMetadataName.h"
#include "engine/assets/ValidationContext.h"
#include "pokemon_rpg/content/metadata/ItemEffects.h"

namespace pokemon_rpg
{
enum class ItemCategory { Medicine, PokeBall, KeyItem, TM, Berry, HeldItem, Misc };

// Catalog entry for one item type (items/<id>.item.json). Inventories store
// itemId + quantity only —
// this is display name, description, icon,
// stacking rules, and what using the item does.
struct ItemMetadata : public engine::AssetMetadataName {
    std::string description;
    ItemCategory category = ItemCategory::Misc;
    std::string icon;            // not used yet
    int maxStack = 99;
    // What using the item does, in order (InventoryService::use). Empty = only
    // removes it (e.g. poke balls, key items). Shared because entries are
    // copied while loading; an effect is immutable.
    std::vector<std::shared_ptr<const ItemEffect>> effects;

    // Every key is optional; "displayName" defaults to the id. "effects" is read
    // through `effects`.
    static ItemMetadata read(engine::JsonReader& in, const std::string& id, const ItemEffectRegistry& effects);
    // maxStack >= 1, then each effect's validator (ItemEffectRegistry), e.g.
    // heal amount >= 1 and an interaction id names an Interaction (link phase).
    static void validate(const ItemMetadata& meta, engine::ValidationContext& ctx, const ItemEffectRegistry& effects);
};

} // namespace pokemon_rpg
