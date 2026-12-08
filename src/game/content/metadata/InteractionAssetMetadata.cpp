#include "game/content/metadata/InteractionAssetMetadata.h"

#include <cstddef>

#include "game/content/metadata/StepRegistry.h"

InteractionAssetMetadata InteractionAssetMetadata::fromJson(const std::string &id, const nlohmann::json &entry,
                                                            const StepRegistry &steps)
{
    InteractionAssetMetadata meta;
    meta.name = id;
    meta.repeatable = entry.value("repeatable", false);
    for (const auto &stepJson : entry.at("steps"))
        meta.steps.push_back(steps.parse(stepJson));
    return meta;
}

void InteractionAssetMetadata::validate(const InteractionAssetMetadata &meta, ValidationContext &ctx,
                                        const StepRegistry &steps)
{
    for (std::size_t i = 0; i < meta.steps.size(); ++i)
        steps.validate(*meta.steps[i], i, ctx);
}
