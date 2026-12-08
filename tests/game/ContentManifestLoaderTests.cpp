// Tests for ContentManifestLoader (game/content/ContentManifestLoader.h): the
// manifest is the only list of content files (S20). Fixtures:
// fixtures/content/ (a complete asset root) and fixtures/broken/manifest/
// (missing files, wrong types, a duplicate id, a path out of the root).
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
    TEST_CASE("every listed path is resolved under the asset root")
    {
        const std::filesystem::path root = TestAssets::fixture("content").lexically_normal();
        const ContentManifest manifest = ContentManifestLoader::load(FileSystemAssetResolver(root));

        REQUIRE(manifest.metadata.size() == 1);
        CHECK(manifest.metadata[0] == root / "metadata" / "things.json");
        REQUIRE(manifest.maps.size() == 1);
        CHECK(manifest.maps[0].id == 910);
        CHECK(manifest.maps[0].path == root / "maps" / "start.json");
        CHECK(manifest.tileSheet == root / "textures" / "tiles.png");
        CHECK(manifest.uiFont == root / "fonts" / "ui.otf");
    }

    TEST_CASE("a broken manifest lists every problem in one exception")
    {
        const std::filesystem::path root = TestAssets::fixture("broken/manifest").lexically_normal();
        const std::string at = (root / "manifest.json").generic_string() + ": ";
        const std::string dir = root.generic_string();

        CHECK(loadError(root) ==
              "ContentManifest: 9 errors:"
              "\n  " + at + "metadata[0] names a missing file: " + dir + "/metadata/missing.json" +
              "\n  " + at + "metadata[1] must be a string" +
              "\n  " + at + "metadata[2] 'assets://../../content/manifest.json' leaves the asset root" +
              "\n  " + at + "maps[0].path names a missing file: " + dir + "/maps/missing.json" +
              "\n  " + at + "maps[1]: map id 1 is listed twice" +
              "\n  " + at + "maps[1].path names a missing file: " + dir + "/maps/also_missing.json" +
              "\n  " + at + "maps[2].id must be an integer" +
              "\n  " + at + "tileSheet must be a string" +
              "\n  " + at + "fonts.ui must be a string");
    }

    TEST_CASE("a missing manifest fails the load")
    {
        const std::string error = loadError(TestAssets::fixture("maps")); // a folder without manifest.json
        CHECK(error.starts_with("ContentManifest: "));
    }
}
