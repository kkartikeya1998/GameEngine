// Tests for ContentManifestLoader (game/content/ContentManifestLoader.h), which
// reads game.json. Fixtures: fixtures/content/ (a complete asset root),
// fixtures/broken/manifest/ (wrong type, missing and unknown keys, a path out
// of the root) and fixtures/broken/missing_font/.
#include <doctest/doctest.h>

#include <filesystem>
#include <string>

#include "TestAssets.h"
#include "engine/assets/FileSystemAssetResolver.h"
#include "engine/utility/EngineExceptions.h"
#include "game/content/ContentManifestLoader.h"

namespace
{
    // The AssetLoadException message loading the manifest under `root` throws, or "".
    std::string loadError(const std::filesystem::path &root)
    {
        try
        {
            (void)ContentManifestLoader::load(FileSystemAssetResolver(root));
        }
        catch (const AssetLoadException &e)
        {
            return e.what();
        }
        return "";
    }
}

TEST_SUITE("ContentManifestLoader")
{
    TEST_CASE("game.json names the start scene, the player and the font, resolved under the asset root")
    {
        const std::filesystem::path root = TestAssets::fixture("content").lexically_normal();
        const ContentManifest manifest = ContentManifestLoader::load(FileSystemAssetResolver(root));

        CHECK(manifest.startScene == "start");
        CHECK(manifest.player == "player");
        CHECK(manifest.uiFont == root / "fonts" / "ui.otf");
    }

    TEST_CASE("a broken manifest lists every problem in one exception")
    {
        const std::filesystem::path root = TestAssets::fixture("broken/manifest").lexically_normal();
        const std::string at = (root / "game.json").generic_string() + ": ";

        CHECK(loadError(root) ==
              "ContentManifest: 5 errors:"
              "\n  " + at + "startScene: expected a string, got 1" +
              "\n  " + at + "player: required key is missing" +
              "\n  " + at + "fonts.ui: 'assets://../../content/fonts/ui.otf' leaves the asset root" +
              "\n  " + at + "fonts.title: unknown key" +
              "\n  " + at + "maps: unknown key");
    }

    TEST_CASE("a font that doesn't exist fails the load")
    {
        const std::filesystem::path root = TestAssets::fixture("broken/missing_font").lexically_normal();
        CHECK(loadError(root) == "ContentManifest: 1 error:\n  " + (root / "game.json").generic_string() +
                                     ": fonts.ui: names a missing file: " +
                                     (root / "fonts" / "ui.otf").generic_string());
    }

    TEST_CASE("a missing manifest fails the load")
    {
        const std::string error = loadError(TestAssets::fixture("scripts")); // a folder without game.json
        CHECK(error.starts_with("ContentManifest: "));
    }
}
