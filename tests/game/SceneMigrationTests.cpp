// The converted content (scripts/convert_assets.py, A08b) must give the same
// world as the old loaders: the same tiles, entities and components for both
// maps. The one intended difference: bushes have no collider (FORMAT.md §9.4).
// fixtures/shipped/ has copies of the new files and of what they replace:
// old_maps/, old_objects.json and old_tileset.json. The old Bulbasaur comes
// from creatures/old_creatures.json.
#include <doctest/doctest.h>

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

#include "EntityCompare.h"
#include "TestAssets.h"
#include "engine/ecs/ComponentRegistry.h"
#include "engine/ecs/EngineComponents.h"
#include "engine/ecs/EntityFactory.h"
#include "engine/ecs/systems/AnimationSystem.h"
#include "game/core/ContentManifest.h"
#include "game/core/Random.h"
#include "game/ecs/GameComponents.h"
#include "game/ecs/animation/MovementAnimationSystem.h"
#include "game/ecs/animation/PmdClipResolver.h"
#include "game/ecs/factories/GameEntityFactory.h"
#include "game/session/MapSpawner.h"
#include "game/session/SceneSpawner.h"
#include "game/session/SessionContent.h"
#include "game/world/MapParser.h"

namespace
{
    constexpr int kTileSize = 128;
    constexpr float kOldWildSpeed = 60.f; // what GameConfig::wildPokemonSpeed was

    bool isBush(const std::string &spriteId) { return spriteId.find("Bushes") != std::string::npos; }

    // "SS_Object_TreeMedium" -> "props/tree_medium", "SS_Object_Rock01" -> "props/rock_01".
    std::string propPrefab(const std::string &archetype)
    {
        std::string id = "props/";
        const std::string name = archetype.substr(std::string("SS_Object_").size());
        for (std::size_t i = 0; i < name.size(); ++i)
        {
            const auto c = static_cast<unsigned char>(name[i]);
            const bool startsNumber = i > 0 && std::isdigit(c) && !std::isdigit(static_cast<unsigned char>(name[i - 1]));
            if ((i > 0 && std::isupper(c)) || startsNumber)
                id += '_';
            id += static_cast<char>(std::tolower(c));
        }
        return id;
    }

    struct Fixture
    {
        Fixture() : assets(config()), content(load()), entities(makeGameEntityFactory(assets)) {}

        static EngineConfig config()
        {
            EngineConfig config; // no asset root: the images aren't in the fixtures
            config.tileSize = kTileSize;
            return config;
        }

        // Old and new entries together: only the fox's clips share a name, and
        // it is on neither map.
        SessionContent load()
        {
            GameAssets::registerSections(assets);
            TestAssets::load(assets, {"creatures/old_creatures.json", "shipped/old_objects.json",
                                      "shipped/old_tileset.json", "shipped"});
            assets.finalize();
            registerEngineComponents(components);
            registerGameComponents(components, newRandom);
            return SessionContent::load(TestAssets::fixture("shipped"),
                                        ContentManifest{"route_1", "characters/player", {}}, JsonMetadataSource{},
                                        components, assets);
        }

        static MapDescription oldMap(const std::string &file)
        {
            auto map = MapParser::parseFile(TestAssets::fixture("shipped/old_maps") / file);
            REQUIRE(map.ok());
            return std::move(map).value();
        }

        const Scene &scene(const std::string &id) const
        {
            const Scene *scene = content.scenes.find(id);
            REQUIRE(scene != nullptr);
            return *scene;
        }

        // In the order they were created.
        static std::vector<EntityID> entitiesOf(Registry &world)
        {
            auto ids = world.collect<PositionComponent>();
            std::ranges::sort(ids, {}, &EntityID::index);
            return ids;
        }

        void checkSameMap(const std::string &file, const std::string &sceneId) const
        {
            const MapDescription description = oldMap(file);
            const Map oldTiles = MapSpawner::buildMap(description, assets, static_cast<float>(kTileSize));
            const Map &newTiles = scene(sceneId).map;
            REQUIRE(newTiles.getWidth() == oldTiles.getWidth());
            REQUIRE(newTiles.getHeight() == oldTiles.getHeight());
            CHECK(newTiles.getTileSize() == oldTiles.getTileSize());
            REQUIRE(oldTiles.layers().size() == 1);
            REQUIRE(newTiles.layers().size() == 1);
            const TileLayer &oldLayer = oldTiles.layers()[0];
            const TileLayer &newLayer = newTiles.layers()[0];
            CHECK(newLayer.tileset.imagePath == oldLayer.tileset.imagePath);
            CHECK(newLayer.tileset.scale == oldLayer.tileset.scale);
            for (int y = 0; y < oldTiles.getHeight(); ++y)
                for (int x = 0; x < oldTiles.getWidth(); ++x)
                {
                    CAPTURE(x);
                    CAPTURE(y);
                    const Tileset::Tile *oldTile = oldTiles.tileOf(oldLayer, x, y);
                    const Tileset::Tile *newTile = newTiles.tileOf(newLayer, x, y);
                    REQUIRE(oldTile != nullptr);
                    REQUIRE(newTile != nullptr);
                    CHECK(newTile->rect == oldTile->rect);
                    const bool sameTerrain =
                        newTiles.tile_at(x, y).getTerrain() == oldTiles.tile_at(x, y).getTerrain();
                    CHECK(sameTerrain);
                }
        }

        // Returns the number of entities.
        std::size_t checkSameEntities(const std::string &file, const std::string &sceneId)
        {
            Registry oldWorld;
            Registry newWorld;
            MapSpawner::spawnEntities(oldMap(file), oldWorld, assets, entities, kOldWildSpeed, oldRandom);
            SceneSpawner::spawnEntities(scene(sceneId), newWorld, content.prefabs);

            const std::vector<EntityID> oldIds = entitiesOf(oldWorld);
            const std::vector<EntityID> newIds = entitiesOf(newWorld);
            REQUIRE(newIds.size() == oldIds.size());
            for (std::size_t i = 0; i < oldIds.size(); ++i)
            {
                CAPTURE(i);
                checkSame({oldWorld, oldIds[i], newWorld, newIds[i]});
            }

            // One update: the old creatures choose their clip and every animated
            // sprite gets its picture.
            MovementAnimationSystem::update(oldWorld);
            MovementAnimationSystem::update(newWorld);
            AnimationSystem(assets, PmdClipResolver::make(assets)).update(oldWorld, 0.01f);
            AnimationSystem(assets).update(newWorld, 0.01f);
            for (std::size_t i = 0; i < oldIds.size(); ++i)
            {
                CAPTURE(i);
                EntityCompare::checkSamePicture({oldWorld, oldIds[i], newWorld, newIds[i]});
            }
            return oldIds.size();
        }

        static void checkSame(const EntityCompare::Pair &pair)
        {
            const std::string &sprite = pair.oldWorld.get<SpriteAssetComponent>(pair.oldEntity)->assetId;
            CAPTURE(sprite);
            EntityCompare::checkSameComponentsButCollider(pair);
            if (isBush(sprite))
                CHECK_FALSE(pair.newWorld.has<CollisionComponent>(pair.newEntity));
            else
                EntityCompare::checkSamePresence<CollisionComponent>(pair);
            EntityCompare::checkSameValues(pair);
        }

        AssetDatabase assets;
        Random oldRandom{7}; // the same seed: the same rolled levels
        Random newRandom{7};
        ComponentRegistry components;
        SessionContent content; // after the members load() fills and it refers to
        EntityFactory entities;
    };
}

TEST_SUITE("SceneMigration")
{
    TEST_CASE("both scenes have the tiles of their old map")
    {
        const Fixture f;
        CHECK(f.content.scenes.size() == 2);
        f.checkSameMap("simple_summer.json", "route_1");
        f.checkSameMap("viridian_forest_small.json", "viridian_forest");
    }

    TEST_CASE("both scenes have the entities of their old map, with the same components")
    {
        Fixture f;
        CHECK(f.checkSameEntities("simple_summer.json", "route_1") == 37);
        CHECK(f.checkSameEntities("viridian_forest_small.json", "viridian_forest") == 4);
    }

    TEST_CASE("both scenes start the player where the old maps did")
    {
        const Fixture f;
        for (const char *id : {"route_1", "viridian_forest"})
        {
            const SpawnPoint spawn = f.scene(id).spawns.at(Scene::kDefaultSpawn);
            CHECK(spawn.x == 200.f);
            CHECK(spawn.y == 800.f);
        }
    }

    TEST_CASE("the banner and the Bulbasaur of route_1 have keys of their own for the gift")
    {
        const Fixture f;
        Registry world;
        SceneSpawner::spawnEntities(f.scene("route_1"), world, f.content.prefabs);
        std::vector<std::string> keys;
        world.each<InteractableComponent>([&](EntityID, const InteractableComponent &interactable)
        {
            CHECK(interactable.interactionId == "route1/wild_gift");
            keys.push_back(interactable.targetKey);
        });
        std::ranges::sort(keys);
        CHECK(keys == std::vector<std::string>{"route_1/blue_banner_1", "route_1/bulbasaur_1"});
    }

    // Also the props that stand on neither map.
    TEST_CASE("each of the 33 props equals its old archetype, and only the bushes lose their collider")
    {
        Fixture f;
        std::ifstream file(TestAssets::fixture("shipped/old_objects.json"));
        const nlohmann::json archetypes = nlohmann::json::parse(file).at("archetypes");
        REQUIRE(archetypes.size() == 33);

        Registry world;
        for (const auto &[archetype, unused] : archetypes.items())
        {
            CAPTURE(archetype);
            const EntityID oldProp = world.create();
            REQUIRE(f.entities.populate(world, oldProp, archetype, 250.f, 280.f, RenderLayer::Characters).ok());
            const auto newProp = f.content.prefabs.spawn(world, propPrefab(archetype), {250.f, 280.f});
            REQUIRE(newProp.ok());
            const EntityCompare::Pair pair{world, oldProp, world, newProp.value()};
            Fixture::checkSame(pair);
            EntityCompare::checkSamePicture(pair);
        }
    }
}
