// Tests for the game's asset sections (game/content/GameAssets.h): the
// validators registered by GameAssets::registerSections (Item, Interaction,
// PmdAnimation) report every problem of a broken fixture set in one
// AssetLoadException (S18); references are linked (S19); registerAndLoad
// loads the manifest's files with texture paths resolved (S20).
// Fixtures: tests/game/fixtures/broken/, tests/game/fixtures/content/.
#include <doctest/doctest.h>

#include <string>

#include "TestAssets.h"
#include "engine/assets/FileSystemAssetResolver.h"
#include "engine/utility/EngineExceptions.h"
#include "game/content/ContentManifestLoader.h"
#include "game/content/metadata/PmdAnimationSetMetadata.h"

namespace
{
    // The AssetLoadException message makeAssets(files) throws, or "" if none.
    std::string loadError(std::initializer_list<const char *> files)
    {
        try
        {
            (void)TestAssets::makeAssets(files); // only the exception matters
        }
        catch (const AssetLoadException &e)
        {
            return e.what();
        }
        return "";
    }

    // "<fixture path>:" as the database prints it.
    std::string at(const char *file)
    {
        return TestAssets::fixture(file).generic_string() + ":";
    }
}

TEST_SUITE("GameAssets")
{
    TEST_CASE("the fixtures the other tests load pass validation")
    {
        CHECK(loadError({"items.json", "pmd.json", "session.json", "pmd_archetype.json"}) == "");
    }

    TEST_CASE("a broken fixture set lists every validation error in one exception")
    {
        const std::string interactions = at("broken/interactions.json");
        const std::string items = at("broken/items.json");
        const std::string pmd = at("broken/pmd.json");

        CHECK(loadError({"broken/items.json", "broken/pmd.json", "broken/interactions.json"}) ==
              "AssetDatabase: 13 content errors:"
              "\n  " + interactions + "missingFields: Interaction: step 0 (dialogue): text is required" +
              "\n  " + interactions + "missingFields: Interaction: step 1 (animation): animationId is required" +
              "\n  " + interactions + "missingFields: Interaction: step 2 (battle): trainerId is required" +
              "\n  " + interactions + "missingFields: Interaction: step 3 (wait): waitSeconds must be > 0" +
              "\n  " + interactions + "missingFields: Interaction: step 4 (grant_item): itemId is required" +
              "\n  " + interactions + "missingFields: Interaction: step 4 (grant_item): quantity must be >= 1" +
              "\n  " + items + "negativeHeal: Item: effect 0 (heal): amount must be >= 1 (got -5)" +
              "\n  " + items + "negativeStack: Item: maxStack must be >= 1 (got -2)" +
              "\n  " + items + "zeroStack: Item: maxStack must be >= 1 (got 0)" +
              "\n  " + pmd + "badClips: PmdAnimation: Idle: frameWidth and frameHeight must be > 0 (got 0x40)" +
              "\n  " + pmd + "badClips: PmdAnimation: Idle: frameDurations[1] must be > 0" +
              "\n  " + pmd + "badClips: PmdAnimation: Sleep: frameCount must be > 0 (got 0)" +
              "\n  " + pmd + "shortDurations: PmdAnimation: Walk: frameDurations has 2 entries, frameCount is 4");
    }

    TEST_CASE("entries that fail to parse are listed with the validation errors of the rest")
    {
        const std::string parse = at("broken/parse_errors.json");
        const std::string error = loadError({"broken/parse_errors.json", "broken/items.json"});

        CHECK(error.starts_with("AssetDatabase: 7 content errors:"));
        CHECK(error.find("\n  " + parse + "noSteps: Interaction: ") != std::string::npos);
        CHECK(error.find("\n  " + parse + "unknownStep: Interaction: InteractionAssetMetadata: unknown step type: "
                                          "dance") != std::string::npos);
        CHECK(error.find("\n  " + parse + "stringStack: Item: ") != std::string::npos);
        CHECK(error.find("\n  " + parse + "noDurations: PmdAnimation: Walk: ") != std::string::npos);
        CHECK(error.find("frameDurations") != std::string::npos); // the missing key is named
        CHECK(error.find("\n  " + at("broken/items.json") + "zeroStack: Item: maxStack must be >= 1 (got 0)") !=
              std::string::npos);
    }

    // S20: the manifest's files are loaded, and texture references resolve
    // under the asset root (backslashes included).
    TEST_CASE("registerAndLoad loads the manifest's metadata and resolves texture paths")
    {
        const std::filesystem::path root = TestAssets::fixture("content").lexically_normal();
        EngineConfig config;
        config.assetRoot = root;
        AssetDatabase assets(config);
        GameAssets::registerAndLoad(assets, ContentManifestLoader::load(FileSystemAssetResolver(root)));
        assets.finalize();

        const std::string tiles = (root / "textures" / "tiles.png").generic_string();
        REQUIRE(assets.findRender("rock") != nullptr);
        CHECK(assets.findRender("rock")->RenderData.texturePath == tiles);
        const auto *walker = assets.find<PmdAnimationSetMetadata>("walker");
        REQUIRE(walker != nullptr);
        CHECK(walker->clips.at("Walk").texturePath == tiles);
    }

    // S19 link phase: every kind of cross-reference, plus an archetype field
    // no builder reads (the old "giftInteraction" key).
    TEST_CASE("a typo in any cross-reference fails the load with unknown <type> in field")
    {
        const std::string links = at("broken/links.json");

        CHECK(loadError({"broken/links.json"}) ==
              "AssetDatabase: 6 content errors:"
              "\n  " + links + "badGift: Interaction: unknown Item 'potoin' in field 'steps[1].itemId'" +
              "\n  " + links + "badUse: Item: unknown Interaction 'usePotoin' in field 'effects[1].id'" +
              "\n  " + links + "badRefs: archetypes: unknown Render 'statu' in field 'render'" +
              "\n  " + links + "badRefs: archetypes: unknown Interaction 'usePotoin' in field 'interaction'" +
              "\n  " + links + "badRefs: archetypes: unknown PmdAnimation 'walkr' in field 'pmdAnimation'" +
              "\n  " + links + "oldKey: archetypes: unknown field 'giftInteraction'");
    }
}
