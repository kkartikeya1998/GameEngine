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
    inline std::unique_ptr<AssetDatabase> makeUnvalidatedAssets(std::initializer_list<const char *> names)
    {
        auto assets = std::make_unique<AssetDatabase>(EngineConfig{});
        assets->registerSection<PmdAnimationSetMetadata>("PmdAnimation");
        assets->registerFiles<InteractionAssetMetadata>(
            "Interaction", "interactions", ".interaction.json",
            [steps = StepRegistry::withBuiltinSteps()](JsonReader &in, const std::string &id)
            { return InteractionAssetMetadata::read(in, id, steps); });
        assets->registerFiles<ItemMetadata>(
            "Item", "items", ".item.json",
            [effects = ItemEffectRegistry::withBuiltinEffects()](JsonReader &in, const std::string &id)
            { return ItemMetadata::read(in, id, effects); });
        load(*assets, names);
        assets->finalize();
        return assets;
    }
}
