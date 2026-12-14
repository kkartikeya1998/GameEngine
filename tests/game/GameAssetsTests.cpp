// Tests for the game's asset sections (game/content/GameAssets.h): the
// validators registered by GameAssets::registerSections (Item, Interaction,
// PmdAnimation) report every problem of a broken fixture set in one
// AssetLoadException (S18); references are linked (S19); registerAndLoad
// loads the asset files by folder (A06), with image paths resolved (S20).
// Fixtures: tests/game/fixtures/broken/, tests/game/fixtures/content/.
#include <doctest/doctest.h>

#include <string>

#include "../engine/TempFolder.h"
#include "TestAssets.h"
#include "engine/utility/EngineExceptions.h"
#include "game/content/metadata/InteractionAssetMetadata.h"
#include "game/content/metadata/ItemMetadata.h"
#include "game/content/metadata/PmdAnimationSetMetadata.h"
#include "game/content/metadata/Tileset.h"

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

    // "\n  <file>: " for a file with one asset.
    std::string in(const std::string &file)
    {
        return "\n  " + TestAssets::fixture(file.c_str()).generic_string() + ": ";
    }
}

TEST_SUITE("GameAssets")
{
    TEST_CASE("the fixtures the other tests load pass validation")
    {
        CHECK(loadError({"scripts", "pmd.json", "session.json", "pmd_archetype.json"}) == "");
    }

    TEST_CASE("a broken fixture set lists every validation error in one exception")
    {
        const std::string bad = in("broken/values/interactions/badValues.interaction.json");
        const std::string items = "broken/values/items/";
        const std::string pmd = at("broken/pmd.json");

        CHECK(loadError({"broken/values", "broken/pmd.json"}) ==
              "AssetDatabase: 13 content errors:" +
              bad + "steps[0].text: must not be empty" +
              bad + "steps[1].animation: must not be empty" +
              bad + "steps[2].trainer: must not be empty" +
              bad + "steps[3].seconds: must be > 0" +
              bad + "steps[4].item: unknown Item 'nope'" +
              bad + "steps[4].quantity: must be >= 1 (got 0)" +
              in(items + "negativeHeal.item.json") + "effects[0].amount: must be >= 1 (got -5)" +
              in(items + "negativeStack.item.json") + "maxStack: must be >= 1 (got -2)" +
              in(items + "zeroStack.item.json") + "maxStack: must be >= 1 (got 0)" +
              "\n  " + pmd + "badClips: PmdAnimation: Idle: frameWidth and frameHeight must be > 0 (got 0x40)" +
              "\n  " + pmd + "badClips: PmdAnimation: Idle: frameDurations[1] must be > 0" +
              "\n  " + pmd + "badClips: PmdAnimation: Sleep: frameCount must be > 0 (got 0)" +
              "\n  " + pmd + "shortDurations: PmdAnimation: Walk: frameDurations has 2 entries, frameCount is 4");
    }

    TEST_CASE("entries that fail to parse are listed with the validation errors of the rest")
    {
        const std::string root = "broken/parse_errors/";
        const std::string error = loadError({"broken/parse_errors.json", "broken/parse_errors", "broken/values"});
        const auto lists = [&](const std::string &line) { return error.find(line) != std::string::npos; };

        // 8 in parse_errors/, 1 in parse_errors.json, 9 in values/.
        CHECK(error.starts_with("AssetDatabase: 18 content errors:"));
        CHECK(lists(in(root + "interactions/noSteps.interaction.json") + "steps: required key is missing"));
        CHECK(lists(in(root + "interactions/unknownStep.interaction.json") + "steps[0].type: unknown step type 'dance'"));
        CHECK(lists(in(root + "interactions/typo.interaction.json") + "steps[1].text: required key is missing"));
        CHECK(lists(in(root + "interactions/typo.interaction.json") + "steps[1].txet: unknown key"));
        CHECK(lists(in(root + "items/stringStack.item.json") + "maxStack: expected an integer, got \"lots\""));
        CHECK(lists(in(root + "items/unknownCategory.item.json") + "category: expected one of \"medicine\", "));
        CHECK(lists(in(root + "items/oldKeys.item.json") + "healAmount: unknown key"));
        CHECK(lists(in(root + "items/oldKeys.item.json") + "interactionId: unknown key"));
        CHECK(lists("\n  " + at("broken/parse_errors.json") + "noDurations: PmdAnimation: Walk: "));
        CHECK(lists("frameDurations")); // the missing key is named
        CHECK(lists(in("broken/values/items/zeroStack.item.json") + "maxStack: must be >= 1 (got 0)"));
    }

    TEST_CASE("items and interactions left in a metadata file are an error that says where they go")
    {
        TempFolder folder("old_layout");
        folder.write("old.json", R"({"components": {"Item": {"potion": {}}, "Interaction": {}}})");
        const std::string file = (folder.path() / "old.json").generic_string();
        AssetDatabase assets(EngineConfig{});
        GameAssets::registerSections(assets);
        assets.loadFile(file, JsonMetadataSource{});
        std::string error;
        try
        {
            assets.finalize();
        }
        catch (const AssetLoadException &e)
        {
            error = e.what();
        }
        CHECK(error.find("\n  " + file + ": components.Item: has one file per entry: items/<id>.item.json") !=
              std::string::npos);
        CHECK(error.find("\n  " + file +
                         ": components.Interaction: has one file per entry: interactions/<id>.interaction.json") !=
              std::string::npos);
    }

    // S20: image references resolve under the asset root (backslashes
    // included), in a metadata file too.
    TEST_CASE("registerAndLoad loads the asset files of every folder, with image paths resolved")
    {
        const std::filesystem::path root = TestAssets::fixture("content").lexically_normal();
        EngineConfig config;
        config.assetRoot = root;
        AssetDatabase assets(config);
        GameAssets::registerAndLoad(assets, root);
        assets.loadFile(root / "metadata" / "things.json", JsonMetadataSource{});
        assets.finalize();

        const std::string tiles = (root / "textures" / "tiles.png").generic_string();
        REQUIRE(assets.find<Tileset>("grass") != nullptr);
        CHECK(assets.find<Tileset>("grass")->imagePath == tiles);
        REQUIRE(assets.findRender("rock") != nullptr);
        CHECK(assets.findRender("rock")->RenderData.texturePath == tiles);
        const auto *walker = assets.find<PmdAnimationSetMetadata>("walker");
        REQUIRE(walker != nullptr);
        CHECK(walker->clips.at("Walk").texturePath == tiles);
        const auto *berry = assets.find<ItemMetadata>("berry"); // content/items/berry.item.json
        REQUIRE(berry != nullptr);
        CHECK(berry->category == ItemCategory::Berry);
    }

    // S19 link phase: every kind of cross-reference, plus an archetype field
    // no builder reads (the old "giftInteraction" key).
    TEST_CASE("a typo in any cross-reference fails the load with unknown <type> in field")
    {
        const std::string links = at("broken/links.json");

        CHECK(loadError({"broken/links.json", "broken/links"}) ==
              "AssetDatabase: 6 content errors:" +
              in("broken/links/interactions/badGift.interaction.json") + "steps[1].item: unknown Item 'potoin'" +
              in("broken/links/items/badUse.item.json") + "effects[1].interaction: unknown Interaction 'usePotoin'" +
              "\n  " + links + "badRefs: archetypes: unknown Render 'statu' in field 'render'" +
              "\n  " + links + "badRefs: archetypes: unknown Interaction 'usePotoin' in field 'interaction'" +
              "\n  " + links + "badRefs: archetypes: unknown PmdAnimation 'walkr' in field 'pmdAnimation'" +
              "\n  " + links + "oldKey: archetypes: unknown field 'giftInteraction'");
    }
}
