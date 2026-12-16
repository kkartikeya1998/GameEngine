#include "pokemon_rpg/content/metadata/ItemMetadata.h"
#include <format>

namespace pokemon_rpg
{
using engine::JsonReader;
using engine::ValidationContext;

ItemMetadata ItemMetadata::read(JsonReader& in, const std::string& id, const ItemEffectRegistry& effects) {
    ItemMetadata m;
    m.name        = in.optional("displayName", id);
    m.description = in.optional("description", std::string());
    m.category    = in.oneOf<ItemCategory>("category",
                                           {{"medicine", ItemCategory::Medicine},
                                            {"pokeball", ItemCategory::PokeBall},
                                            {"key_item", ItemCategory::KeyItem},
                                            {"tm", ItemCategory::TM},
                                            {"berry", ItemCategory::Berry},
                                            {"held_item", ItemCategory::HeldItem},
                                            {"misc", ItemCategory::Misc}},
                                           ItemCategory::Misc);
    m.icon        = in.optional("icon", std::string());
    m.maxStack    = in.optional("maxStack", 99);
    if (in.contains("effects"))
        m.effects = effects.parseList(in);
    return m;
}

void ItemMetadata::validate(const ItemMetadata& meta, ValidationContext& ctx, const ItemEffectRegistry& effects) {
    if (meta.maxStack < 1)
        ctx.errorAt("maxStack", std::format("must be >= 1 (got {})", meta.maxStack));
    effects.validateList(meta.effects, ctx);
}

} // namespace pokemon_rpg
