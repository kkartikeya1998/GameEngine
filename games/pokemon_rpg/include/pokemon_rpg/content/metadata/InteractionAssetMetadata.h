#pragma once
#include <memory>
#include <string>
#include <vector>
#include "engine/assets/JsonReader.h"
#include "engine/assets/metadata/AssetMetadataName.h"
#include "engine/assets/ValidationContext.h"
#include "pokemon_rpg/content/metadata/InteractionSteps.h"

namespace pokemon_rpg
{
class StepRegistry;

// An interaction script (interactions/<id>.interaction.json): steps run in
// order by InteractionDirector. `name` is the id.
struct InteractionAssetMetadata : public engine::AssetMetadataName {
    // false (the default): runs once per target, then does nothing (D6).
    bool repeatable = false;
    StepList steps;

    // Reads "steps" (required) through `steps` and the optional "repeatable".
    static InteractionAssetMetadata read(engine::JsonReader& in, const std::string& id, const StepRegistry& steps);
    // Runs each step's validator (StepRegistry): values and links, e.g. the
    // "item" of a grant_item must name an Item.
    static void validate(const InteractionAssetMetadata& meta, engine::ValidationContext& ctx, const StepRegistry& steps);
};

} // namespace pokemon_rpg
