// Tests for MapLoader (game/world/MapLoader.h), using fixture maps under
// tests/game/fixtures/maps/. S03: a missing or mistyped key used to be
// operator[] on a const json (undefined behaviour); now it is an
// EngineException naming the map file.
#include <doctest/doctest.h>

#include <string>

#include "TestAssets.h"
#include "engine/ecs/EntityFactory.h"
#include "engine/ecs/Registry.h"
#include "engine/utility/EngineExceptions.h"
#include "game/ecs/interaction/WorldItemComponent.h"
#include "game/world/Map.h"
#include "game/world/MapLoader.h"

namespace
{
    struct Fixture
    {
        std::unique_ptr<AssetDatabase> assets = TestAssets::makeItemAssets();
        EntityFactory entities{*assets};
        MapLoader loader{*assets, entities, TestAssets::fixture("maps")};
        Registry registry;
        Map map{1, 1};
    };

    // Loads `mapId` and returns the EngineException message, or "" if it loaded.
    std::string loadError(Fixture &f, int mapId)
    {
        try
        {
            f.loader.loadInto(f.registry, f.map, mapId);
        }
        catch (const EngineException &e)
        {
            return e.what();
        }
        return {};
    }
}

TEST_SUITE("MapLoader")
{
    TEST_CASE("a valid map loads, and unknown tiles and archetypes are skipped, not fatal")
    {
        Fixture f;
        CHECK(loadError(f, 900).empty());
        CHECK(f.map.getWidth() == 2);
        CHECK(f.map.getHeight() == 1);
        CHECK(f.registry.view<WorldItemComponent>().empty());
    }

    TEST_CASE("an unknown map id throws EngineException")
    {
        Fixture f;
        CHECK(loadError(f, 12345).find("map id 12345 not found") != std::string::npos);
    }

    TEST_CASE("a missing required map key throws EngineException with the map path")
    {
        Fixture f;
        const std::string error = loadError(f, 901);
        CHECK(error.find("missing_height.json") != std::string::npos);
        CHECK(error.find("height") != std::string::npos);
    }

    TEST_CASE("a map object without an origin throws EngineException with the map path")
    {
        Fixture f;
        CHECK(loadError(f, 902).find("object_without_origin.json") != std::string::npos);
    }

    TEST_CASE("a wild creature without a speciesId throws EngineException with the map path")
    {
        Fixture f;
        CHECK(loadError(f, 903).find("wild_without_species.json") != std::string::npos);
    }

    TEST_CASE("a map size that is not positive throws EngineException with the map path")
    {
        Fixture f;
        CHECK(loadError(f, 904).find("zero_width.json") != std::string::npos);
    }

    TEST_CASE("a mistyped map key throws EngineException with the map path")
    {
        Fixture f;
        CHECK(loadError(f, 905).find("width_is_string.json") != std::string::npos);
    }
}
