#pragma once
// TestAssets::makeUnvalidatedAssets: loads fixtures with the game sections
// registered WITHOUT their validators. Separate from TestAssets.h so that only
// the runtime-guard tests include the metadata headers.
#include <initializer_list>
#include <memory>

#include "TestAssets.h"
#include "game/content/metadata/InteractionAssetMetadata.h"
#include "game/content/metadata/ItemMetadata.h"
#include "game/content/metadata/PmdAnimationSetMetadata.h"
#include "game/content/metadata/StepRegistry.h"

namespace TestAssets
{
    // Like makeAssets, but the game sections are registered without their
    // validators, so content that finalize() would reject (fixtures/broken/)
    // still loads. Only for tests of the runtime guards that stay behind
    // validation (D28). Parse errors still throw.
    inline std::unique_ptr<AssetDatabase> makeUnvalidatedAssets(std::initializer_list<const char *> files)
    {
        auto assets = std::make_unique<AssetDatabase>(EngineConfig{});
        assets->registerSection<PmdAnimationSetMetadata>("PmdAnimation");
        assets->registerSection<InteractionAssetMetadata>(
            "Interaction", [steps = StepRegistry::withBuiltinSteps()](const std::string &id, const nlohmann::json &entry)
            { return InteractionAssetMetadata::fromJson(id, entry, steps); });
        assets->registerSection<ItemMetadata>(
            "Item", [effects = ItemEffectRegistry::withBuiltinEffects()](const std::string &id, const nlohmann::json &entry)
            { return ItemMetadata::fromJson(id, entry, effects); });
        for (const char *file : files)
            assets->loadFile(fixture(file), JsonMetadataSource{});
        assets->finalize();
        return assets;
    }
}
