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
#include "pokemon_rpg/content/GameAssets.h"
#include "pokemon_rpg/content/metadata/ItemEffects.h"
#include "pokemon_rpg/content/metadata/MoveMotions.h"
#include "pokemon_rpg/content/metadata/StepRegistry.h"

namespace pokemon_rpg
{
namespace TestAssets
{
    inline std::filesystem::path fixture(const char *name)
    {
        return std::filesystem::path(GAME_TEST_FIXTURES_DIR) / name;
    }

    inline void load(engine::AssetDatabase &assets, std::initializer_list<const char *> names)
    {
        for (const char *name : names)
            assets.loadFolder(fixture(name), engine::JsonMetadataSource{});
    }

    // Loads the named fixture folders, in order, into a finalized database. Each
    // is laid out like assets/.
    // Interaction steps are parsed through `steps` (the built-in ones if not given).
    // Item effects are parsed through `effects` (the built-in ones if not given).
    // Move motions are parsed through `motions` (the built-in ones if not given).
    inline std::unique_ptr<engine::AssetDatabase> makeAssets(std::initializer_list<const char *> names,
                                                     StepRegistry steps = StepRegistry::withBuiltinSteps(),
                                                     ItemEffectRegistry effects = ItemEffectRegistry::withBuiltinEffects(),
                                                     MotionRegistry motions = MotionRegistry::withBuiltinMotions())
    {
        auto assets = std::make_unique<engine::AssetDatabase>(engine::EngineConfig{});
        GameAssets::registerSections(*assets, std::make_shared<const StepRegistry>(std::move(steps)),
                                     std::make_shared<const ItemEffectRegistry>(std::move(effects)),
                                     std::make_shared<const MotionRegistry>(std::move(motions)));
        load(*assets, names);
        assets->finalize();
        return assets;
    }

    // fixtures/scripts/: items "potion" (maxStack 99, heals 10), "ball" (maxStack 3, no
    // effects), "doubleHeal" (heals 3, then 4), "giftBox" (starts giftPotion);
    // interactions "giftPotion" (one grant_item step: 1 potion),
    // "dialogueThenGift" (dialogue, grant 1 potion, dialogue),
    // "battleThenGift" (battle stub, grant 1 potion), "waitThenGift" and
    // "repeatableGift" (like giftPotion, with "repeatable": true); repeatable
    // too, "teamBattle" (a leader's: only a dialogue once it is beaten, else a
    // battle) and "battleThenAsk" (a battle, then whether the target is beaten).
    // "waitThenBattle" (0.1 s), "dialogueThenBattle" and "battleTwice" end with a battle.
    inline std::unique_ptr<engine::AssetDatabase> makeItemAssets() { return makeAssets({"scripts"}); }

    // fixtures/broken/ holds content validation rejects (load it with
    // TestUnvalidatedAssets.h to test the runtime guards): values/ (items
    // "zeroStack" maxStack 0, "negativeStack" maxStack -2, "negativeHeal" heal
    // amount -5; interaction "badValues"), links/ (references to nothing) and
    // parse_errors/ (missing, unknown and mistyped keys).
}

} // namespace pokemon_rpg
