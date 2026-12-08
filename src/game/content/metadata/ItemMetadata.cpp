#include "game/content/metadata/ItemMetadata.h"
#include <cstddef>
#include <format>
#include <stdexcept>

namespace {
ItemCategory categoryFromString(const std::string& s) {
    if (s == "medicine")  return ItemCategory::Medicine;
    if (s == "pokeball")  return ItemCategory::PokeBall;
    if (s == "key_item")  return ItemCategory::KeyItem;
    if (s == "tm")        return ItemCategory::TM;
    if (s == "berry")     return ItemCategory::Berry;
    if (s == "held_item") return ItemCategory::HeldItem;
    return ItemCategory::Misc;
}
}

ItemMetadata ItemMetadata::fromJson(const std::string& id, const nlohmann::json& entry,
                                   const ItemEffectRegistry& effects) {
    ItemMetadata m;
    m.name        = entry.value("displayName", id);
    m.description = entry.value("description", "");
    m.category    = categoryFromString(entry.value("category", "misc"));
    m.icon        = entry.value("icon", "");
    m.maxStack    = entry.value("maxStack", 99);

    // "healAmount" and "interactionId" were replaced by "effects" in S22 and
    // removed in S30. They fail the parse rather than being ignored, so old
    // content can't silently lose its effect (D40).
    for (const char* removed : {"healAmount", "interactionId"})
        if (entry.contains(removed))
            throw std::runtime_error(
                std::format("ItemMetadata: \"{}\" is no longer supported; write \"effects\" instead", removed));

    if (entry.contains("effects"))
        for (const auto& effect : entry.at("effects"))
            m.effects.push_back(effects.parse(effect));
    return m;
}

void ItemMetadata::validate(const ItemMetadata& meta, ValidationContext& ctx, const ItemEffectRegistry& effects) {
    if (meta.maxStack < 1)
        ctx.error(std::format("maxStack must be >= 1 (got {})", meta.maxStack));
    for (std::size_t i = 0; i < meta.effects.size(); ++i)
        effects.validate(*meta.effects[i], i, ctx);
}
