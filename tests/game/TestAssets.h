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

    // Item fixture: "potion" (maxStack 99, heals 10), "ball" (maxStack 3);
    // interactions "giftPotion" (one grant_item step: 1 potion),
    // "dialogueThenGift" (dialogue, grant 1 potion, dialogue),
    // "battleThenGift" (battle stub, grant 1 potion) and "waitThenGift".
    inline std::unique_ptr<AssetDatabase> makeItemAssets() { return makeAssets({"items.json"}); }

    // PMD fixture: "walker" has a Walk clip of 4 frames, 6 ticks each.
    inline std::unique_ptr<AssetDatabase> makePmdAssets() { return makeAssets({"pmd.json"}); }

    // fixtures/broken/ holds content validation rejects (load it with
    // TestUnvalidatedAssets.h to test the runtime guards): items.json ("zeroStack"
    // maxStack 0, "negativeStack" maxStack -2, "negativeHeal" healAmount -5),
    // pmd.json ("shortDurations": Walk with frameCount 4 but two durations;
    // "badClips"), interactions.json (missing step fields) and
    // parse_errors.json (entries whose parser throws).
}
