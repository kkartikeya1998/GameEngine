#include "pokemon_rpg/content/metadata/ItemEffects.h"

#include <format>

#include "pokemon_rpg/content/metadata/InteractionAssetMetadata.h"

namespace pokemon_rpg
{
using engine::JsonReader;

ItemEffectRegistry ItemEffectRegistry::withBuiltinEffects()
{
    ItemEffectRegistry effects;
    effects.add<HealEffect>(
        "heal",
        [](JsonReader &in)
        {
            HealEffect e;
            e.amount = in.required<int>("amount");
            return e;
        },
        [](const HealEffect &e, EffectCheck &check)
        { check.expect(e.amount >= 1, "amount", std::format("must be >= 1 (got {})", e.amount)); });
    effects.add<InteractionEffect>(
        "interaction",
        [](JsonReader &in)
        {
            InteractionEffect e;
            e.interactionId = in.required<std::string>("interaction");
            return e;
        },
        [](const InteractionEffect &e, EffectCheck &check)
        { check.require<InteractionAssetMetadata>(e.interactionId, "interaction"); });
    return effects;
}

} // namespace pokemon_rpg
