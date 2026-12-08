#include "game/content/metadata/ItemMetadata.h"
#include <cstddef>
#include <format>
#include <stdexcept>

#include "engine/logging/Logger.h"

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

    const bool hasEffects = entry.contains("effects");
    // Deprecated fields (S22): converted through the registry, so they are
    // validated exactly like the "effects" they stand for.
    auto legacy = [&](const char* key, const nlohmann::json& effect) {
        if (hasEffects)
            throw std::runtime_error(std::format("ItemMetadata: \"{}\" and \"effects\" together; use only \"effects\"", key));
        LOG_WARNING(std::format("ItemMetadata: '{}' uses deprecated \"{}\"; write \"effects\": [{}]", id, key,
                                effect.dump()));
        m.effects.push_back(effects.parse(effect));
    };
    if (entry.contains("healAmount")) {
        const int amount = entry.at("healAmount").get<int>();
        if (amount != 0) // 0 meant "no heal"
            legacy("healAmount", {{"type", "heal"}, {"amount", amount}});
        else if (hasEffects)
            throw std::runtime_error("ItemMetadata: \"healAmount\" and \"effects\" together; use only \"effects\"");
    }
    if (entry.contains("interactionId"))
        legacy("interactionId", {{"type", "interaction"}, {"id", entry.at("interactionId").get<std::string>()}});

    if (hasEffects)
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
