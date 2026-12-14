#pragma once
#include <memory>
#include <string>
#include <vector>
#include "engine/assets/JsonReader.h"
#include "engine/assets/metadata/AssetMetadataName.h"
#include "engine/assets/ValidationContext.h"
#include "game/content/metadata/InteractionSteps.h"

class StepRegistry;

// An interaction script (interactions/<id>.interaction.json): steps run in
// order by InteractionDirector. `name` is the id.
struct InteractionAssetMetadata : public AssetMetadataName {
    // false (the default): runs once per target, then does nothing (D6).
    bool repeatable = false;
    // Shared because entries are copied while loading; a step is immutable.
    std::vector<std::shared_ptr<const InteractionStep>> steps;

    // Reads "steps" (required) through `steps` and the optional "repeatable".
    static InteractionAssetMetadata read(JsonReader& in, const std::string& id, const StepRegistry& steps);
    // Runs each step's validator (StepRegistry): values and links, e.g. the
    // "item" of a grant_item must name an Item.
    static void validate(const InteractionAssetMetadata& meta, ValidationContext& ctx, const StepRegistry& steps);
};
