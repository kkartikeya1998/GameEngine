// Tests for SceneLibrary and SceneSpawner (pokemon_rpg/session/): the scenes of
// fixtures/scenes/ as maps, spawns and entities, and a folder with broken
// scenes.
#include <doctest/doctest.h>

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "TempFolder.h"
#include "TestScenes.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "pokemon_rpg/ecs/interaction/InteractableComponent.h"
#include "pokemon_rpg/ecs/interaction/WorldItemComponent.h"
#include "pokemon_rpg/content/metadata/Species.h"
#include "pokemon_rpg/ecs/battle/CreatureComponent.h"
#include "pokemon_rpg/ecs/battle/TeamComponent.h"
#include "pokemon_rpg/ecs/npc/SwarmComponent.h"
#include "pokemon_rpg/session/SceneLibrary.h"
#include "pokemon_rpg/session/SceneParser.h"
#include "pokemon_rpg/session/SceneSpawner.h"

namespace pokemon_rpg
{
using engine::CollisionComponent;
using engine::EntityID;
using engine::JsonMetadataSource;
using engine::PositionComponent;
using engine::Registry;
using engine::SpriteAssetComponent;
using engine::TempFolder;

namespace
{
    struct Fixture : TestScenes
    {
        Fixture() : scenes(loadScenes()), route(*scenes.find("route_1")) {}

        SceneLibrary loadScenes() const
        {
            auto library =
                SceneLibrary::load(TestAssets::fixture("scenes/scenes"), JsonMetadataSource{}, prefabs, assets);
            const std::string first = library.ok() ? "" : library.error().front();
            REQUIRE_MESSAGE(library.ok(), first);
            return std::move(library.value());
        }

        // Spawns route_1 into an empty registry: its entities, in file order.
        std::vector<EntityID> spawnRoute(Registry &registry) const
        {
            SceneSpawner::spawnEntities(route, registry, prefabs);
            auto ids = registry.collect<PositionComponent>();
            std::ranges::sort(ids, {}, &EntityID::index);
            REQUIRE(ids.size() == route.entities.size());
            return ids;
        }

        SceneLibrary scenes;
        const Scene &route;
    };
}

TEST_SUITE("SceneLibrary")
{
    TEST_CASE("a scene's id is its path, and unknown ids aren't found")
    {
        Fixture f;
        CHECK(f.scenes.size() == 2);
        CHECK(f.route.id == "route_1");
        CHECK(f.route.name == "Route 1");
        REQUIRE(f.scenes.find("town/house") != nullptr);
        CHECK(f.scenes.find("town/house")->id == "town/house");
        CHECK(f.scenes.find("house") == nullptr);
    }

    TEST_CASE("the map has the scene's layers and their strongest terrain")
    {
        Fixture f;
        const Map &map = f.route.map;
        CHECK(map.getWidth() == 3);
        CHECK(map.getHeight() == 2);
        CHECK(map.getTileSize() == 128.f);
        REQUIRE(map.layers().size() == 2);
        CHECK(map.layers()[0].name == "ground");
        CHECK(map.layers()[0].cells == std::vector<int>{0, 1, 2, 0, 3, -1});
        CHECK(map.layers()[1].name == "above");

        CHECK((map.tile_at(0, 0).getTerrain() == TerrainType::Ground));
        CHECK((map.tile_at(1, 0).getTerrain() == TerrainType::Wall)); // from the upper layer
        CHECK((map.tile_at(2, 0).getTerrain() == TerrainType::Wall)); // from the lower one
        CHECK((map.tile_at(1, 1).getTerrain() == TerrainType::Water));
    }

    TEST_CASE("spawns are named, in world pixels")
    {
        Fixture f;
        REQUIRE(f.route.spawns.size() == 2);
        CHECK(f.route.spawns.at("default").x == 192.f);
        CHECK(f.route.spawns.at("default").y == 192.f);
        CHECK(f.route.spawns.at("north").x == 64.f);
        CHECK(f.route.spawns.at("north").y == 0.f);
    }

    TEST_CASE("areas are named, in world pixels, and a scene without any has none (D150)")
    {
        Fixture f;
        CHECK(f.route.areas.empty());

        const auto parsed = SceneParser::parse(nlohmann::json::parse(R"({
            "name": "Test", "size": [5, 3],
            "layers": [{"name": "ground", "tileset": "summer",
                        "tiles": [[0, 1, 0, 1, 0], [0, 1, 0, 1, 0], [0, 1, 0, 1, 0]]}],
            "spawns": {"default": [1, 1]},
            "areas": {"pond_field": {"at": [1, 0.5], "size": [3.5, 2.25]}, "all": {"at": [0, 0], "size": [5, 3]}},
            "entities": []
        })"), "test", f.prefabs, f.assets);
        const std::string first = parsed.ok() ? "" : parsed.error().front();
        REQUIRE_MESSAGE(parsed.ok(), first);

        const auto &areas = parsed.value().areas;
        REQUIRE(areas.size() == 2);
        REQUIRE(areas.contains("pond_field"));
        REQUIRE(areas.contains("all"));
        CHECK((areas.at("pond_field") == engine::FloatRect{{128.f, 64.f}, {448.f, 288.f}}));
        CHECK((areas.at("all") == engine::FloatRect{{0.f, 0.f}, {640.f, 384.f}}));
    }

    TEST_CASE("every bad scene of the folder is reported with its file")
    {
        TestScenes f;
        TempFolder root("scene_library_broken");
        root.write("a.scene.json", "{ not json");
        root.write("b/c.scene.json", R"({"name": "C", "size": [1, 1], "spawns": {"default": [0, 0]}, "entities": [],
                                         "layers": [{"name": "ground", "tileset": "summer", "tiles": [[9]]}]})");
        root.write("_draft.scene.json", "{}");
        const auto library = SceneLibrary::load(root.path(), JsonMetadataSource{}, f.prefabs, f.assets);
        REQUIRE_FALSE(library.ok());
        REQUIRE(library.error().size() == 2);
        CHECK(library.error()[0].starts_with((root.path() / "a.scene.json").generic_string() + ": "));
        CHECK(library.error()[1] == (root.path() / "b/c.scene.json").generic_string() +
                                        ": layers[0].tiles: tile (0, 0): 9 is out of range, the tileset has 4 tiles");
    }
}

TEST_SUITE("SceneSpawner")
{
    TEST_CASE("entities spawn in file order at their positions, with their overrides")
    {
        Fixture f;
        Registry registry;
        const std::vector<EntityID> ids = f.spawnRoute(registry);

        const auto &tree = *registry.get<PositionComponent>(ids[0]);
        CHECK(tree.x == 65.f); // 0.5078125 tiles, exactly
        CHECK(tree.y == 224.f);
        CHECK(registry.has<SpriteAssetComponent>(ids[0]));
        CHECK(registry.has<CollisionComponent>(ids[0]));
        CHECK_FALSE(registry.has<CollisionComponent>(ids[1])); // "collider": null

        const auto *wild = registry.get<CreatureComponent>(ids[3]);
        REQUIRE(wild != nullptr);
        CHECK(wild->species == f.assets.handle<Species>("bulbasaur"));
        CHECK(wild->level >= 3);
        CHECK(wild->level <= 5);

        const auto *item = registry.get<WorldItemComponent>(ids[4]);
        REQUIRE(item != nullptr);
        CHECK(item->itemId == "potion");
    }

    TEST_CASE("an interactable's target key is the scene's and the entity's id, every time")
    {
        Fixture f;
        for (int visit = 0; visit < 2; ++visit)
        {
            Registry registry;
            const std::vector<EntityID> ids = f.spawnRoute(registry);
            REQUIRE(registry.has<InteractableComponent>(ids[2]));
            CHECK(registry.get<InteractableComponent>(ids[2])->options[0].interactionId == "welcome");
            CHECK(registry.get<InteractableComponent>(ids[2])->targetKey == "route_1/sign");
            REQUIRE(registry.has<InteractableComponent>(ids[3]));
            CHECK(registry.get<InteractableComponent>(ids[3])->options[0].interactionId == "gift"); // from the placement
            CHECK(registry.get<InteractableComponent>(ids[3])->targetKey == "route_1/bulba");
            CHECK_FALSE(registry.has<InteractableComponent>(ids[4]));
        }
    }

    TEST_CASE("a swarm gets its creatures' ids, wherever it is placed, and gathers around its leader (D118)")
    {
        Fixture f;
        // Entities 0 and 4: a led swarm before its creatures, a leaderless one after them.
        const auto parsed = SceneParser::parse(nlohmann::json::parse(R"({
            "name": "Test", "size": [4, 2],
            "layers": [{"name": "ground", "tileset": "summer", "tiles": [[0, 1, 0, 1], [0, 1, 0, 1]]}],
            "spawns": {"default": [1, 1]},
            "entities": [
                {"prefab": "flock", "at": [2, 1],
                 "components": {"swarm": {"leader": "b", "members": ["c", "a"], "roam": [1, 1]}}},
                {"id": "a", "prefab": "creature", "at": [1, 1]},
                {"id": "b", "prefab": "creature", "at": [3, 1.5]},
                {"id": "c", "prefab": "creature", "at": [2, 2]},
                {"id": "pair", "prefab": "flock", "at": [2.5, 1],
                 "components": {"swarm": {"members": ["d", "e"], "roam": [1, 1]}}},
                {"id": "d", "prefab": "creature", "at": [1, 0.5]},
                {"id": "e", "prefab": "creature", "at": [2, 0.5]},
                {"id": "loner", "prefab": "creature", "at": [3, 0.5]}
            ]})"), "test", f.prefabs, f.assets);
        const std::string first = parsed.ok() ? "" : parsed.error().front();
        REQUIRE_MESSAGE(parsed.ok(), first);

        Registry registry;
        SceneSpawner::spawnEntities(parsed.value(), registry, f.prefabs);
        auto ids = registry.collect<PositionComponent>();
        std::ranges::sort(ids, {}, &EntityID::index);
        REQUIRE(ids.size() == 8);

        const auto *led = registry.get<SwarmComponent>(ids[0]);
        REQUIRE(led != nullptr);
        CHECK(led->leader == ids[2]);
        CHECK(led->members == std::vector<EntityID>{ids[3], ids[1]}); // in the order it names them
        CHECK(led->focus == engine::Vec2f{3.f * 128.f, 1.5f * 128.f}); // the leader's position

        const auto *pair = registry.get<SwarmComponent>(ids[4]);
        REQUIRE(pair != nullptr);
        CHECK(pair->leader == engine::NullEntity);
        CHECK(pair->members == std::vector<EntityID>{ids[5], ids[6]});
        CHECK(pair->focus == engine::Vec2f{2.5f * 128.f, 128.f}); // its own

        for (const std::size_t i : {1u, 2u, 3u}) // the leader too
        {
            REQUIRE(registry.has<SwarmMemberComponent>(ids[i]));
            CHECK(registry.get<SwarmMemberComponent>(ids[i])->swarm == ids[0]);
        }
        for (const std::size_t i : {5u, 6u})
        {
            REQUIRE(registry.has<SwarmMemberComponent>(ids[i]));
            CHECK(registry.get<SwarmMemberComponent>(ids[i])->swarm == ids[4]);
        }
        CHECK_FALSE(registry.has<SwarmMemberComponent>(ids[7]));
        CHECK_FALSE(registry.has<SwarmMemberComponent>(ids[0]));
    }

    TEST_CASE("a team's leader gets its field in world pixels, and its members aren't in the scene (D157)")
    {
        Fixture f;
        const auto parsed = SceneParser::parse(nlohmann::json::parse(R"({
            "name": "Test", "size": [5, 3],
            "layers": [{"name": "ground", "tileset": "summer",
                        "tiles": [[0, 1, 0, 1, 0], [0, 1, 0, 1, 0], [0, 1, 0, 1, 0]]}],
            "spawns": {"default": [1, 1]},
            "areas": {"other": {"at": [0, 0], "size": [3, 2]}, "pond": {"at": [1.5, 0.5], "size": [3.5, 2.25]}},
            "entities": [{"id": "leader", "prefab": "creature", "at": [1, 1], "components": {
                "wander": null, "movement": {"speed": 60}, "interactable": {"interaction": "gift"},
                "team": {"field": "pond", "members": [{"species": "charmander", "level": 5}]}}}]
        })"), "test", f.prefabs, f.assets);
        const std::string first = parsed.ok() ? "" : parsed.error().front();
        REQUIRE_MESSAGE(parsed.ok(), first);

        Registry registry;
        SceneSpawner::spawnEntities(parsed.value(), registry, f.prefabs);
        const auto ids = registry.collect<PositionComponent>();
        REQUIRE(ids.size() == 1);
        const auto *team = registry.get<TeamComponent>(ids[0]);
        REQUIRE(team != nullptr);
        CHECK((team->field == engine::FloatRect{{192.f, 64.f}, {448.f, 288.f}}));
    }
}

} // namespace pokemon_rpg
