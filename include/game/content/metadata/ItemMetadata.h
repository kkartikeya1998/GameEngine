#pragma once
#include <memory>
#include <string>
#include <vector>
#include "engine/assets/metadata/AssetMetadataName.h"
#include "engine/assets/ValidationContext.h"
#include "external/json.hpp"
#include "game/content/metadata/ItemEffects.h"

enum class ItemCategory { Medicine, PokeBall, KeyItem, TM, Berry, HeldItem, Misc };

// Catalog entry for one item type. Inventories store itemId + quantity only —
// this is display name, description, icon,
// stacking rules, and what using the item does.
struct ItemMetadata : public AssetMetadataName {
    std::string description;
    ItemCategory category = ItemCategory::Misc;
    std::string icon;            // key into render/atlas lookup, same convention as RenderAssetMetadata's sprite key
    int maxStack = 99;
    // What using the item does, in order (InventoryService::use). Empty = only
    // removes it (e.g. poke balls, key items). Shared because entries are
    // copied while loading; an effect is immutable.
    std::vector<std::shared_ptr<const ItemEffect>> effects;

    // Parses "effects" (optional) through `effects` (an unknown type throws).
    // Deprecated since S22: "healAmount": N (N != 0) is read as a heal effect
    // and "interactionId": "x" as an interaction effect, each with a WARN;
    // either one together with "effects" is a parse error.
    static ItemMetadata fromJson(const std::string& id, const nlohmann::json& entry,
                                 const ItemEffectRegistry& effects);
    // maxStack >= 1, then each effect's validator (ItemEffectRegistry), e.g.
    // heal amount >= 1 and an interaction id names an Interaction (link phase).
    static void validate(const ItemMetadata& meta, ValidationContext& ctx, const ItemEffectRegistry& effects);
};