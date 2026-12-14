#pragma once
// Builds a finalized AssetDatabase from tests/game/fixtures/, registering the
// game sections through GameAssets::registerSections but loading only fixtures.
// Include the metadata headers a test reads directly.
#include <filesystem>
#include <initializer_list>
#include <memory>
#include <utility>

#include "engine/assets/AssetDatabase.h"
#include "engine/assets/source/JsonMetadataSource.h"
#include "engine/core/EngineConfig.h"
#include "game/content/GameAssets.h"
#include "game/content/metadata/ItemEffects.h"
#include "game/content/metadata/StepRegistry.h"

namespace TestAssets
{
    inline std::filesystem::path fixture(const char *name)
    {
        return std::filesystem::path(GAME_TEST_FIXTURES_DIR) / name;
    }

    inline void load(AssetDatabase &assets, std::initializer_list<const char *> names)
    {
        for (const char *name : names)
        {
            const std::filesystem::path path = fixture(name);
            if (std::filesystem::is_directory(path))
                assets.loadFolder(path, JsonMetadataSource{});
            else
                assets.loadFile(path, JsonMetadataSource{});
        }
    }

    // Loads the named fixtures, in order, into a finalized database: a file as
    // a metadata file, a folder as an asset root with one file per asset.
    // Interaction steps are parsed through `steps` (the built-in ones if not given).
    // Item effects are parsed through `effects` (the built-in ones if not given).
    inline std::unique_ptr<AssetDatabase> makeAssets(std::initializer_list<const char *> names,
                                                     StepRegistry steps = StepRegistry::withBuiltinSteps(),
                                                     ItemEffectRegistry effects = ItemEffectRegistry::withBuiltinEffects())
    {
        auto assets = std::make_unique<AssetDatabase>(EngineConfig{});
        GameAssets::registerSections(*assets, std::make_shared<const StepRegistry>(std::move(steps)),
                                     std::make_shared<const ItemEffectRegistry>(std::move(effects)));
        load(*assets, names);
        assets->finalize();
        return assets;
    }

    // fixtures/scripts/: items "potion" (maxStack 99, heals 10), "ball" (maxStack 3, no
    // effects), "doubleHeal" (heals 3, then 4), "giftBox" (starts giftPotion);
    // interactions "giftPotion" (one grant_item step: 1 potion),
    // "dialogueThenGift" (dialogue, grant 1 potion, dialogue),
    // "battleThenGift" (battle stub, grant 1 potion), "waitThenGift" and
    // "repeatableGift" (like giftPotion, with "repeatable": true).
    inline std::unique_ptr<AssetDatabase> makeItemAssets() { return makeAssets({"scripts"}); }

    // PMD fixture: "walker" has a Walk clip of 4 frames, 6 ticks each.
    inline std::unique_ptr<AssetDatabase> makePmdAssets() { return makeAssets({"pmd.json"}); }

    // fixtures/broken/ holds content validation rejects (load it with
    // TestUnvalidatedAssets.h to test the runtime guards): values/ (items
    // "zeroStack" maxStack 0, "negativeStack" maxStack -2, "negativeHeal" heal
    // amount -5; interaction "badValues"), pmd.json ("shortDurations": Walk with
    // frameCount 4 but two durations; "badClips"), links.json and links/
    // (references to nothing), parse_errors.json (an entry whose parser throws)
    // and parse_errors/ (missing, unknown and mistyped keys).
}
