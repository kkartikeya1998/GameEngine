// Tests for MapLinks (game/session/MapLinks.h): the load-time check of map
// files against the asset database (S30b). Uses session.json ("grass", "wall",
// archetypes "player" and "sign"), items.json (items "potion" and "ball",
// interaction "giftPotion"), maps/placements.json (species 4, which has no
// archetype here) and session_maps/ (start.json is map 910, second.json 911).
#include <doctest/doctest.h>

#include <memory>
#include <string>
#include <vector>

#include "TestAssets.h"
#include "engine/utility/EngineExceptions.h"
#include "game/session/MapLinks.h"
#include "game/world/MapParser.h"

namespace
{
    std::unique_ptr<AssetDatabase> assets() { return TestAssets::makeAssets({"session.json", "items.json"}); }

    // A 2x2 map whose references all resolve.
    MapDescription goodMap()
    {
        MapDescription map;
        map.source = "test.json";
        map.width = 2;
        map.height = 2;
        map.tiles = {"grass", "wall", "grass", "grass"};
        map.objects = {PlacedObject{"sign", {}, "giftPotion"}};
        map.items = {PlacedItem{"sign", "potion", 1, {}, std::nullopt}};
        return map;
    }

    // The AssetLoadException message checkAll throws, or "".
    std::string checkAllError(const std::vector<MapRef> &maps)
    {
        try
        {
            MapLinks::checkAll(maps, *assets());
        }
        catch (const AssetLoadException &e)
        {
            return e.what();
        }
        return "";
    }
}

TEST_SUITE("MapLinks")
{
    TEST_CASE("a map whose references all resolve has no errors")
    {
        CHECK(MapLinks::check(goodMap(), *assets()).empty());
    }

    TEST_CASE("every unknown reference is reported once, with its place in the file")
    {
        MapDescription map = goodMap();
        map.tiles = {"lava", "mud", "lava", "grass"};
        map.objects = {PlacedObject{"sign", {}, "noSuchScript"}, PlacedObject{"statue", {}, std::nullopt}};
        map.creatures = {PlacedCreature{4, 5, 5, {}, {}, std::nullopt}};
        map.items = {PlacedItem{"crate", "elixir", 1, {}, "giftPotion"}};

        const std::vector<std::string> expected = {
            "test.json: tiles: unknown render id 'lava' (2 tiles, first at (0,0))",
            "test.json: tiles: unknown render id 'mud' (1 tile, first at (1,0))",
            "test.json: map_objects[0]: unknown interaction 'noSuchScript'",
            "test.json: map_objects[1]: unknown archetype 'statue'",
            "test.json: wild_pokemon[0]: unknown species 4 (no archetype 'species4')",
            "test.json: item_pickups[0]: unknown archetype 'crate'",
            "test.json: item_pickups[0]: unknown item 'elixir'",
        };
        CHECK(MapLinks::check(map, *assets()) == expected);
    }

    TEST_CASE("a parsed map file is checked like one built in code")
    {
        auto parsed = MapParser::parseFile(TestAssets::fixture("maps") / "placements.json");
        REQUIRE(parsed.ok());
        const std::vector<std::string> errors = MapLinks::check(parsed.value(), *assets());
        REQUIRE(errors.size() == 1);
        CHECK(errors[0].ends_with(": wild_pokemon[0]: unknown species 4 (no archetype 'species4')"));
    }

    TEST_CASE("checkAll passes listed maps whose ids and references are right")
    {
        const auto dir = TestAssets::fixture("session_maps");
        CHECK(checkAllError({MapRef{910, dir / "start.json"}, MapRef{911, dir / "second.json"}}) == "");
    }

    TEST_CASE("checkAll lists every problem of every map in one exception")
    {
        const auto dir = TestAssets::fixture("session_maps");
        const std::string error = checkAllError({MapRef{1, dir / "start.json"},
                                                 MapRef{2, dir / "missing.json"},
                                                 MapRef{912, TestAssets::fixture("maps") / "placements.json"}});
        CHECK(error.starts_with("MapLinks: 3 content errors:\n  "));
        CHECK(error.find("start.json: id 910, but the manifest lists the file as map 1") != std::string::npos);
        CHECK(error.find("\n  map 2: engine/assetError[FileNotFound]") != std::string::npos);
        CHECK(error.find("placements.json: wild_pokemon[0]: unknown species 4") != std::string::npos);
    }
}
