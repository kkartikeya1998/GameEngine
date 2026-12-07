// Tests for MapLoader (game/world/MapLoader.h), using fixture maps under
// tests/game/fixtures/maps/. S03: a missing or mistyped key used to be
// operator[] on a const json (undefined behaviour); now it is an
// EngineException naming the map file.
#include <doctest/doctest.h>

#include <cstdint>
#include <string>
#include <vector>

#include "TestAssets.h"
#include "engine/ecs/EntityFactory.h"
#include "engine/ecs/Registry.h"
#include "engine/utility/EngineExceptions.h"
#include "game/core/GameConfig.h"
#include "game/core/Random.h"
#include "game/ecs/interaction/WorldItemComponent.h"
#include "game/ecs/npc/WanderAIComponent.h"
#include "game/ecs/npc/WildSpawnComponent.h"
#include "game/world/Map.h"
#include "game/world/MapLoader.h"

namespace
{
    GameConfig testConfig()
    {
        GameConfig config;
        config.tileSize = 32.f;          // not the game's 128, so tests see the injected value
        config.wildPokemonSpeed = 42.f;
        return config;
    }

    struct Fixture
    {
        explicit Fixture(std::uint32_t seed = 1) : random(seed) {}

        GameConfig config = testConfig();
        Random random;
        std::unique_ptr<AssetDatabase> assets = TestAssets::makeItemAssets();
        EntityFactory entities{*assets};
        MapLoader loader{*assets, entities, config, TestAssets::fixture("maps")};
        Registry registry;
        Map map{1, 1, config.tileSize};
    };

    // Loads map 906 (wild_levels.json) and returns the wild levels in view order
    // (the same for the same load sequence).
    std::vector<int> wildLevels(std::uint32_t seed)
    {
        Fixture f{seed};
        f.loader.loadInto(f.registry, f.map, 906, f.random);
        std::vector<int> levels;
        for (EntityID id : f.registry.view<WildSpawnComponent>())
            levels.push_back(f.registry.get<WildSpawnComponent>(id)->level);
        return levels;
    }

    // Loads `mapId` and returns the EngineException message, or "" if it loaded.
    std::string loadError(Fixture &f, int mapId)
    {
        try
        {
            f.loader.loadInto(f.registry, f.map, mapId, f.random);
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
        CHECK(f.map.getTileSize() == f.config.tileSize);
        CHECK(f.registry.view<WorldItemComponent>().empty());
    }

    TEST_CASE("wild levels are rolled in [level_min, level_max] with the injected Random")
    {
        const std::vector<int> levels = wildLevels(5);
        REQUIRE(levels.size() == 9);
        for (int level : levels)
        {
            CHECK(level >= 3);
            CHECK(level <= 30);
        }
        CHECK(wildLevels(5) == levels); // same seed, same rolls
    }

    TEST_CASE("wild creatures get the configured wander speed")
    {
        Fixture f;
        f.loader.loadInto(f.registry, f.map, 906, f.random);
        const auto wanderers = f.registry.view<WanderAIComponent>();
        REQUIRE(wanderers.size() == 9);
        for (EntityID id : wanderers)
            CHECK(f.registry.get<WanderAIComponent>(id)->wanderSpeed == f.config.wildPokemonSpeed);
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

    TEST_CASE("a map's optional spawn is read, and a map without one has none")
    {
        Fixture f;
        REQUIRE(loadError(f, 907).empty());
        REQUIRE(f.map.spawn().has_value());
        CHECK(f.map.spawn()->x == 48.f);
        CHECK(f.map.spawn()->y == 24.5f);

        REQUIRE(loadError(f, 900).empty()); // reloading replaces the spawn too
        CHECK_FALSE(f.map.spawn().has_value());
    }

    TEST_CASE("a spawn without y throws EngineException with the map path")
    {
        Fixture f;
        CHECK(loadError(f, 908).find("spawn_without_y.json") != std::string::npos);
    }
}
