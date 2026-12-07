#pragma once
// Builds a finalized AssetDatabase from tests/game/fixtures/, registering the
// same game sections as GameAssets::registerAndLoad but loading only fixtures.
#include <filesystem>
#include <memory>

#include "engine/assets/AssetDatabase.h"
#include "engine/assets/source/JsonMetadataSource.h"
#include "engine/core/EngineConfig.h"
#include "game/assets/metadata/InteractionAssetMetadata.h"
#include "game/assets/metadata/ItemMetadata.h"
#include "game/assets/metadata/PmdAnimationSetMetadata.h"

namespace TestAssets
{
    inline std::filesystem::path fixture(const char *name)
    {
        return std::filesystem::path(GAME_TEST_FIXTURES_DIR) / name;
    }

    // Item fixture: "potion" (maxStack 99, heals 10) and "ball" (maxStack 3).
    inline std::unique_ptr<AssetDatabase> makeItemAssets()
    {
        auto assets = std::make_unique<AssetDatabase>(EngineConfig{});
        assets->registerSection<PmdAnimationSetMetadata>("PmdAnimation");
        assets->registerSection<InteractionAssetMetadata>("Interaction");
        assets->registerSection<ItemMetadata>("Item");
        assets->loadFile(fixture("items.json"), JsonMetadataSource{});
        assets->finalize();
        return assets;
    }
}
