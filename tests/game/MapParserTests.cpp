// Tests for MapParser (game/world/MapParser.h) on fixture maps under
// tests/game/fixtures/maps/. Every failure is an AssetError naming the file
// (S03 made bad keys errors instead of operator[] UB; S16 made them Results).
#include <doctest/doctest.h>

#include <string>

#include "TestAssets.h"
#include "game/world/MapParser.h"

namespace
{
    Result<MapDescription, AssetError> parse(const char *file)
    {
        return MapParser::parseFile(TestAssets::fixture("maps") / file);
    }

    // The error of a parse expected to fail, checked to name the file.
    AssetError errorOf(const char *file)
    {
        auto result = parse(file);
        REQUIRE_FALSE(result.ok());
        CHECK(result.error().assetId.find(file) != std::string::npos);
        return result.error();
    }
}

TEST_SUITE("MapParser")
{
    TEST_CASE("a valid map is described as written, without resolving ids")
    {
        auto result = parse("valid.json");
        REQUIRE(result.ok());
        const MapDescription &map = result.value();
        CHECK(map.id == 900);
        CHECK(map.width == 2);
        CHECK(map.height == 1);
        CHECK(map.tiles == std::vector<std::string>{"grass", "grass"});
        CHECK(map.source.find("valid.json") != std::string::npos);
        CHECK_FALSE(map.spawn.has_value());
        CHECK(map.objects.empty());
        CHECK(map.creatures.empty());
        REQUIRE(map.items.size() == 1);
        CHECK(map.items[0].archetype == "unknownArchetype"); // MapSpawner skips it later
        CHECK(map.items[0].itemId == "potion");
        CHECK(map.items[0].quantity == 1);
        CHECK_FALSE(map.items[0].interaction.has_value());
    }

    TEST_CASE("objects, creatures and items keep their origin, fields and interaction")
    {
        auto result = parse("placements.json");
        REQUIRE(result.ok());
        const MapDescription &map = result.value();

        REQUIRE(map.objects.size() == 2);
        CHECK(map.objects[0].archetype == "sign");
        CHECK(map.objects[0].origin.x == 10.f);
        CHECK(map.objects[0].origin.y == 20.f);
        CHECK(map.objects[0].interaction == "giftPotion");
        CHECK_FALSE(map.objects[1].interaction.has_value());

        REQUIRE(map.creatures.size() == 1);
        const PlacedCreature &creature = map.creatures[0];
        CHECK(creature.speciesId == 4);
        CHECK(creature.levelMin == 5); // no level keys: 5
        CHECK(creature.levelMax == 5);
        CHECK(creature.interaction == "giftPotion"); // read from the older "giftInteraction"
        REQUIRE(creature.allowedTiles.size() == 2);
        CHECK(creature.allowedTiles[1].x == 1);

        REQUIRE(map.items.size() == 1);
        CHECK(map.items[0].itemId == "ball");
        CHECK(map.items[0].quantity == 2);
        CHECK(map.items[0].origin.y == 80.f);
    }

    TEST_CASE("wild levels default level_min to level, and level_max to level_min")
    {
        auto result = parse("wild_levels.json");
        REQUIRE(result.ok());
        const auto &creatures = result.value().creatures;
        REQUIRE(creatures.size() == 9);
        CHECK(creatures[0].levelMin == 3);
        CHECK(creatures[0].levelMax == 30);
        CHECK(creatures[8].levelMin == 9);
        CHECK(creatures[8].levelMax == 9);
    }

    TEST_CASE("an optional spawn is read")
    {
        auto result = parse("with_spawn.json");
        REQUIRE(result.ok());
        REQUIRE(result.value().spawn.has_value());
        CHECK(result.value().spawn->x == 48.f);
        CHECK(result.value().spawn->y == 24.5f);
    }

    TEST_CASE("a missing file is FileNotFound and malformed JSON is ParseFailure")
    {
        CHECK(errorOf("no_such_map.json").code == AssetErrorCode::FileNotFound);
        CHECK(errorOf("malformed.json").code == AssetErrorCode::ParseFailure);
    }

    TEST_CASE("a missing required key is SchemaMismatch naming the key")
    {
        const AssetError error = errorOf("missing_height.json");
        CHECK(error.code == AssetErrorCode::SchemaMismatch);
        CHECK(error.context.find("height") != std::string::npos);
    }

    TEST_CASE("each schema rule is a SchemaMismatch")
    {
        for (const char *file : {"object_without_origin.json", "wild_without_species.json", "zero_width.json",
                                 "width_is_string.json", "spawn_without_y.json", "wrong_tile_count.json",
                                 "both_interaction_keys.json"})
        {
            CAPTURE(file);
            CHECK(errorOf(file).code == AssetErrorCode::SchemaMismatch);
        }
    }

    TEST_CASE("a wrong tile count says what was expected")
    {
        CHECK(errorOf("wrong_tile_count.json").context.find("tile count 3") != std::string::npos);
    }
}
