#include "pokemon_rpg/content/metadata/InteractionAssetMetadata.h"

#include "pokemon_rpg/content/metadata/StepRegistry.h"

namespace pokemon_rpg
{
using engine::JsonReader;
using engine::ValidationContext;

InteractionAssetMetadata InteractionAssetMetadata::read(JsonReader &in, const std::string &id,
                                                        const StepRegistry &steps)
{
    InteractionAssetMetadata meta;
    meta.name = id;
    meta.repeatable = in.optional("repeatable", false);
    meta.steps = steps.parseList(in);
    return meta;
}

void InteractionAssetMetadata::validate(const InteractionAssetMetadata &meta, ValidationContext &ctx,
                                        const StepRegistry &steps)
{
    steps.validateList(meta.steps, ctx);
}

} // namespace pokemon_rpg
