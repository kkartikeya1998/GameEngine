#pragma once
// Builds a finalized AssetDatabase from tests/game/fixtures/, registering the
// game sections through GameAssets::registerSections but loading only fixtures.
// Include the metadata headers a test reads directly.
#include <filesystem>
#include <initializer_list>
#include <memory>

#include "engine/assets/AssetDatabase.h"
#include "engine/assets/source/JsonMetadataSource.h"
#include "engine/core/EngineConfig.h"
#include "game/content/GameAssets.h"

namespace TestAssets
{
    inline std::filesystem::path fixture(const char *name)
    {
        return std::filesystem::path(GAME_TEST_FIXTURES_DIR) / name;
    }

    // Loads the named fixture files, in order, into a finalized database.
    inline std::unique_ptr<AssetDatabase> makeAssets(std::initializer_list<const char *> files)
    {
        auto assets = std::make_unique<AssetDatabase>(EngineConfig{});
        GameAssets::registerSections(*assets);
        for (const char *file : files)
            assets->loadFile(fixture(file), JsonMetadataSource{});
        assets->finalize();
        return assets;
    }

    // Item fixture: "potion" (maxStack 99, heals 10), "ball" (maxStack 3), and
    // the broken "zeroStack" (maxStack 0) and "negativeStack" (maxStack -2);
    // interactions "giftPotion" (one grant_item step: 1 potion),
    // "dialogueThenGift" (dialogue, grant 1 potion, dialogue) and
    // "battleThenGift" (battle stub, grant 1 potion).
    inline std::unique_ptr<AssetDatabase> makeItemAssets() { return makeAssets({"items.json"}); }

    // PMD fixture: "shortDurations" has a Walk clip with frameCount 4 but only
    // two frameDurations.
    inline std::unique_ptr<AssetDatabase> makePmdAssets() { return makeAssets({"pmd.json"}); }
}
