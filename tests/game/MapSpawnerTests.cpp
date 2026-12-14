// Tests for MapSpawner (game/session/MapSpawner.h): tiles from a description,
// and entities with their interactions. Uses session.json ("grass", the solid
// "wall" tile, archetype "sign" whose interaction is dialogueThenGift) and
// items.json (interactions giftPotion and dialogueThenGift).
#include <doctest/doctest.h>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "TestAssets.h"
#include "engine/ecs/EntityFactory.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/PositionComponent.h"
#include "game/content/metadata/Tileset.h"
#include "game/core/Random.h"
#include "game/ecs/factories/GameEntityFactory.h"
#include "game/ecs/interaction/InteractableComponent.h"
#include "game/ecs/interaction/WorldItemComponent.h"
#include "game/ecs/npc/TileRestrictionComponent.h"
#include "game/ecs/npc/WanderAIComponent.h"
#include "game/ecs/npc/WildSpawnComponent.h"
#include "game/session/MapSpawner.h"
#include "game/world/MapParser.h"

namespace
{
    constexpr float kTileSize = 32.f;
    constexpr float kWildSpeed = 42.f;

    struct Fixture
    {
        explicit Fixture(std::uint32_t seed = 7) : random(seed) {}

        std::unique_ptr<AssetDatabase> assets = TestAssets::makeAssets({"session.json", "items.json"});
        EntityFactory entities = makeGameEntityFactory(*assets);
        Registry registry;
        Random random;

        void spawn(const MapDescription &map)
        {
            MapSpawner::spawnEntities(map, registry, *assets, entities, kWildSpeed, random);
        }
    };

    MapDescription parsed(const char *file)
    {
        auto result = MapParser::parseFile(TestAssets::fixture("maps") / file);
        REQUIRE(result.ok());
        return result.value();
    }

    MapDescription oneTileMap()
    {
        MapDescription map;
        map.source = "test";
        map.width = 1;
        map.height = 1;
        map.tiles = {"grass"};
        return map;
    }

    // The InteractableComponent of the entity at (x, y), or null if it has none.
    const InteractableComponent *interactableAt(Registry &registry, float x, float y)
    {
        for (EntityID id : registry.collect<PositionComponent>())
        {
            const auto *pos = registry.get<PositionComponent>(id);
            if (pos->x == x && pos->y == y)
                return registry.get<InteractableComponent>(id);
        }
        FAIL("no entity at that position");
        return nullptr;
    }

    // The interaction of the entity at (x, y), or "" if it has none.
    std::string interactionAt(Registry &registry, float x, float y)
    {
        const auto *interactable = interactableAt(registry, x, y);
        return interactable ? interactable->interactionId : "";
    }

    // The target key of the entity at (x, y), or "(none)" if it isn't interactable.
    std::string targetKeyAt(Registry &registry, float x, float y)
    {
        const auto *interactable = interactableAt(registry, x, y);
        return interactable ? interactable->targetKey : "(none)";
    }
}

TEST_SUITE("MapSpawner")
{
    TEST_CASE("buildMap sizes the map, draws known tiles, walls solid ones and leaves unknown ones blank")
    {
        Fixture f;
        MapDescription desc = oneTileMap();
        desc.width = 3;
        desc.tiles = {"grass", "wall", "nope"};

        const Map map = MapSpawner::buildMap(desc, *f.assets, kTileSize);
        CHECK(map.getWidth() == 3);
        CHECK(map.getHeight() == 1);
        CHECK(map.getTileSize() == kTileSize);
        REQUIRE(map.layers().size() == 1);
        const TileLayer &ground = map.layers()[0];
        REQUIRE(map.tileOf(ground, 0, 0) != nullptr);
        CHECK(map.tileOf(ground, 0, 0)->rect == IntRect{{0, 0}, {64, 64}});
        CHECK(map.tile_at(0, 0).getTerrain() == TerrainType::Ground);
        CHECK(map.tile_at(1, 0).getTerrain() == TerrainType::Wall);
        CHECK(map.tileOf(ground, 2, 0) == nullptr);
    }

    TEST_CASE("the old tile names of a map become one tileset, like the grid file that replaces them")
    {
        EngineConfig config;
        config.tileSize = 128;
        AssetDatabase assets(config);
        GameAssets::registerSections(assets);
        assets.loadFile(TestAssets::fixture("tiles/old_tileset.json"), JsonMetadataSource{});
        assets.loadFile(TestAssets::fixture("tiles/old_other_image.json"), JsonMetadataSource{});
        assets.loadFolder(TestAssets::fixture("tiles"), JsonMetadataSource{});
        assets.finalize();

        MapDescription desc = oneTileMap();
        desc.width = 4;
        desc.tiles = {"SS_Grass58", "Cave01", "SS_Grass28", "SS_Grass58"};
        const Map map = MapSpawner::buildMap(desc, assets, 128.f);
        REQUIRE(map.layers().size() == 1);
        const TileLayer &ground = map.layers()[0];
        CHECK(ground.cells == std::vector<int>{0, TileLayer::kEmpty, 1, 0}); // Cave01 has another image: blank

        const Tileset *summer = assets.find<Tileset>("summer");
        REQUIRE(summer != nullptr);
        CHECK(ground.tileset.imagePath == summer->imagePath);
        CHECK(ground.tileset.scale == summer->scale);
        CHECK(map.tileOf(ground, 0, 0)->rect == summer->tiles.at(57).rect);
        CHECK(map.tileOf(ground, 2, 0)->rect == summer->tiles.at(27).rect);
    }

    TEST_CASE("a placed object's interaction replaces its archetype's, and without one the archetype's stays")
    {
        Fixture f;
        f.spawn(parsed("placements.json"));
        CHECK(interactionAt(f.registry, 10.f, 20.f) == "giftPotion");
        CHECK(interactionAt(f.registry, 30.f, 40.f) == "dialogueThenGift");
    }

    TEST_CASE("creatures and items honour their interaction too")
    {
        Fixture f;
        MapDescription desc = oneTileMap();
        PlacedItem item{"sign", "ball", 2, {71.f, 81.f}, std::string("giftPotion")};
        desc.items = {item};
        f.spawn(desc);
        f.spawn(parsed("placements.json")); // its creature has giftInteraction "giftPotion"

        CHECK(interactionAt(f.registry, 71.f, 81.f) == "giftPotion");
        CHECK(interactionAt(f.registry, 70.f, 80.f) == "dialogueThenGift"); // the file's item: archetype's
        CHECK(interactionAt(f.registry, 50.f, 60.f) == "giftPotion");
    }

    TEST_CASE("every placed interactable gets a target key naming its map, list and index, the same on every load")
    {
        for (int load = 0; load < 2; ++load)
        {
            Fixture f;
            f.spawn(parsed("placements.json")); // map 912
            CHECK(targetKeyAt(f.registry, 10.f, 20.f) == "912/map_objects/0");
            CHECK(targetKeyAt(f.registry, 30.f, 40.f) == "912/map_objects/1"); // archetype's interaction
            CHECK(targetKeyAt(f.registry, 50.f, 60.f) == "912/wild_pokemon/0");
            CHECK(targetKeyAt(f.registry, 70.f, 80.f) == "912/item_pickups/0");
        }
    }

    TEST_CASE("an unknown interaction id is skipped, keeping the archetype's")
    {
        Fixture f;
        MapDescription desc = oneTileMap();
        desc.objects = {PlacedObject{"sign", {1.f, 2.f}, std::string("noSuchInteraction")}};
        f.spawn(desc);
        CHECK(interactionAt(f.registry, 1.f, 2.f) == "dialogueThenGift");
    }

    TEST_CASE("unknown archetypes are skipped, not fatal")
    {
        Fixture f;
        f.spawn(parsed("valid.json")); // one item_pickup with archetype "unknownArchetype"
        CHECK(f.registry.collect<WorldItemComponent>().empty());
        CHECK(f.registry.collect<PositionComponent>().empty());
    }

    TEST_CASE("item pickups carry their item and quantity")
    {
        Fixture f;
        f.spawn(parsed("placements.json"));
        const auto items = f.registry.collect<WorldItemComponent>();
        REQUIRE(items.size() == 1);
        const auto *item = f.registry.get<WorldItemComponent>(items[0]);
        CHECK(item->itemId == "ball");
        CHECK(item->quantity == 2);
    }

    TEST_CASE("creatures wander at the given speed, keep their allowed tiles, and spawn without visuals for an unknown species")
    {
        Fixture f;
        f.spawn(parsed("placements.json")); // species 4 is not in the fixtures
        const auto wild = f.registry.collect<WildSpawnComponent>();
        REQUIRE(wild.size() == 1);
        CHECK(f.registry.get<WildSpawnComponent>(wild[0])->speciesId == 4);
        CHECK(f.registry.get<WildSpawnComponent>(wild[0])->level == 5);
        CHECK(f.registry.get<WanderAIComponent>(wild[0])->wanderSpeed == kWildSpeed);
        REQUIRE(f.registry.has<TileRestrictionComponent>(wild[0]));
    }

    TEST_CASE("wild levels are rolled in [level_min, level_max] with the injected Random")
    {
        const MapDescription desc = parsed("wild_levels.json");
        auto levels = [&desc](std::uint32_t seed)
        {
            Fixture f{seed};
            f.spawn(desc);
            std::vector<int> result;
            for (EntityID id : f.registry.collect<WildSpawnComponent>())
                result.push_back(f.registry.get<WildSpawnComponent>(id)->level);
            return result;
        };

        const std::vector<int> rolled = levels(5);
        REQUIRE(rolled.size() == 9);
        for (int level : rolled)
        {
            CHECK(level >= 3);
            CHECK(level <= 30);
        }
        CHECK(levels(5) == rolled); // same seed, same rolls
    }
}
