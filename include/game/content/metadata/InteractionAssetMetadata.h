#pragma once
#include <memory>
#include <string>
#include <vector>
#include "engine/assets/metadata/AssetMetadataName.h"
#include "engine/assets/ValidationContext.h"
#include "external/json.hpp"
#include "game/content/metadata/InteractionSteps.h"

class StepRegistry;

// An interaction script: steps run in order by InteractionDirector.
struct InteractionAssetMetadata : public AssetMetadataName {
    // false (the default): runs once per target, then does nothing (D6).
    bool repeatable = false;
    // Shared because entries are copied while loading; a step is immutable.
    std::vector<std::shared_ptr<const InteractionStep>> steps;

    // Parses "steps" (required) through `steps` (an unknown type throws) and
    // the optional "repeatable".
    static InteractionAssetMetadata fromJson(const std::string& id, const nlohmann::json& entry,
                                             const StepRegistry& steps);
    // Runs each step's validator (StepRegistry): required fields and links,
    // e.g. a grant_item itemId must name an Item.
    static void validate(const InteractionAssetMetadata& meta, ValidationContext& ctx, const StepRegistry& steps);
};
