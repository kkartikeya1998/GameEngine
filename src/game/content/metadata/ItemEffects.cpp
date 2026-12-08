#include "game/content/metadata/ItemEffects.h"

#include "game/content/metadata/InteractionAssetMetadata.h"

ItemEffectRegistry ItemEffectRegistry::withBuiltinEffects()
{
    ItemEffectRegistry effects;
    effects.add<HealEffect>(
        "heal",
        [](const nlohmann::json &j)
        {
            HealEffect e;
            e.amount = j.at("amount").get<int>();
            return e;
        },
        [](const HealEffect &e, EffectCheck &check)
        { check.expect(e.amount >= 1, std::format("amount must be >= 1 (got {})", e.amount)); });
    effects.add<InteractionEffect>(
        "interaction",
        [](const nlohmann::json &j)
        {
            InteractionEffect e;
            e.interactionId = j.at("id").get<std::string>();
            return e;
        },
        [](const InteractionEffect &e, EffectCheck &check)
        {
            if (e.interactionId.empty())
                check.error("id is required");
            else
                check.require<InteractionAssetMetadata>(e.interactionId, "id");
        });
    return effects;
}
