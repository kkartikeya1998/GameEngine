// Tests for Tileset (game/content/metadata/Tileset.h). fixtures/tiles/ has a
// copy of the old tileset.json and the grid file that replaces it.
#include <doctest/doctest.h>

#include <algorithm>
#include <format>
#include <string>

#include "../engine/TempFolder.h"
#include "TestAssets.h"
#include "engine/utility/EngineExceptions.h"
#include "game/content/metadata/Tileset.h"

namespace
{
    // An asset root with one image and the tileset "t", in a world of 128 px tiles.
    struct Fixture
    {
        Fixture(const std::string &name, const std::string &tileset) : root("tilesets_" + name), assets(config())
        {
            root.write("tiles.png", "x");
            root.write("tilesets/t.tileset.json", tileset);
            GameAssets::registerSections(assets);
            assets.loadFolder(root.path(), JsonMetadataSource{});
        }

        EngineConfig config() const
        {
            EngineConfig config;
            config.tileSize = 128;
            config.assetRoot = root.path();
            return config;
        }

        // The exception's message, or "".
        std::string finalizeError()
        {
            try
            {
                assets.finalize();
            }
            catch (const AssetLoadException &e)
            {
                return e.what();
            }
            return "";
        }

        std::string line(const std::string &message) const
        {
            return "\n  " + (root.path() / "tilesets/t.tileset.json").generic_string() + ": " + message;
        }

        TempFolder root;
        AssetDatabase assets;
    };
}

TEST_SUITE("Tileset")
{
    TEST_CASE("tiles are numbered row by row, and only the listed ones aren't ground")
    {
        Fixture f("valid", R"({"image": "assets://tiles.png", "pixelsPerTile": 64, "columns": 3, "count": 5,
                               "tiles": {"1": {"terrain": "wall"}, "4": {"terrain": "water"}}})");
        REQUIRE(f.finalizeError() == "");
        const Tileset *tileset = f.assets.find<Tileset>("t");
        REQUIRE(tileset != nullptr);
        CHECK(tileset->imagePath == (f.root.path() / "tiles.png").lexically_normal().generic_string());
        CHECK(tileset->scale == 2.f);
        REQUIRE(tileset->tiles.size() == 5);
        CHECK(tileset->tiles[0].rect == IntRect{{0, 0}, {64, 64}});
        CHECK(tileset->tiles[4].rect == IntRect{{64, 64}, {64, 64}});
        CHECK(tileset->tiles[0].terrain == TerrainType::Ground);
        CHECK(tileset->tiles[1].terrain == TerrainType::Wall);
        CHECK(tileset->tiles[4].terrain == TerrainType::Water);
    }

    TEST_CASE("a tile number outside the grid, or not written as a plain number, is an error")
    {
        Fixture f("numbers", R"({"image": "assets://tiles.png", "pixelsPerTile": 64, "columns": 3, "count": 5,
                                 "tiles": {"5": {"terrain": "wall"}, "-1": {"terrain": "wall"},
                                           "01": {"terrain": "wall"}, "x": {"terrain": "wall"}}})");
        const std::string error = f.finalizeError();
        for (const char *key : {"5", "-1", "01", "x"})
            CHECK(error.find(f.line(std::format("tiles.{}: not a tile number from 0 to 4", key))) != std::string::npos);
        CHECK(std::count(error.begin(), error.end(), '\n') == 4);
    }

    TEST_CASE("every bad value is listed with its path")
    {
        SUBCASE("values")
        {
            Fixture f("values", R"({"image": "assets://gone.png", "pixelsPerTile": 0, "columns": 0, "count": 0,
                                    "tiles": {}})");
            const std::string error = f.finalizeError();
            CHECK(error.find(f.line("image: names a missing file")) != std::string::npos);
            CHECK(error.find(f.line("pixelsPerTile: must be > 0")) != std::string::npos);
            CHECK(error.find(f.line("columns: must be > 0")) != std::string::npos);
            CHECK(error.find(f.line("count: must be > 0")) != std::string::npos);
        }
        SUBCASE("keys")
        {
            Fixture f("keys", R"({"image": "assets://tiles.png", "pixelsPerTile": 64, "colums": 3, "count": 5,
                                  "tiles": {"1": {"terrain": "lava"}, "2": {"terrain": "wall", "solid": true}}})");
            const std::string error = f.finalizeError();
            CHECK(error.find(f.line("columns: required key is missing")) != std::string::npos);
            CHECK(error.find(f.line("colums: unknown key")) != std::string::npos);
            CHECK(error.find(f.line("tiles.1.terrain: expected one of")) != std::string::npos);
            CHECK(error.find(f.line("tiles.2.solid: unknown key")) != std::string::npos);
        }
    }

    TEST_CASE("the summer tileset has the same image, scale and rectangles as the 63 old tiles")
    {
        EngineConfig config; // no asset root: the image isn't in the fixtures
        config.tileSize = 128;
        AssetDatabase assets(config);
        GameAssets::registerSections(assets);
        assets.loadFile(TestAssets::fixture("tiles/old_tileset.json"), JsonMetadataSource{});
        assets.loadFolder(TestAssets::fixture("tiles"), JsonMetadataSource{});
        assets.finalize();

        const Tileset *summer = assets.find<Tileset>("summer");
        REQUIRE(summer != nullptr);
        REQUIRE(summer->tiles.size() == assets.renderRepository().size());
        for (std::size_t i = 0; i < summer->tiles.size(); ++i)
        {
            const std::string oldName = std::format("SS_Grass{:02}", i + 1);
            CAPTURE(oldName);
            const RenderAssetMetadata *old = assets.findRender(oldName);
            REQUIRE(old != nullptr);
            CHECK(summer->tiles[i].rect == old->RenderData.textureRect);
            CHECK(summer->imagePath == old->RenderData.texturePath);
            CHECK(summer->scale == old->RenderData.renderScale);
        }
    }
}
