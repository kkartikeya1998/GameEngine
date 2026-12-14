// The player, wild creature, fox and pickup prefabs of fixtures/creatures/.
// The player and the creatures must get the components and values that
// makePlayer and makeWildPokemon give them. How their animations play is
// compared in AnimationSetMigrationTests.cpp.
#include <doctest/doctest.h>

#include <string>
#include <utility>

#include "EntityCompare.h"
#include "TestAssets.h"
#include "engine/ecs/EngineComponents.h"
#include "engine/ecs/EntityFactory.h"
#include "engine/ecs/PrefabLibrary.h"
#include "engine/ecs/systems/AnimationSystem.h"
#include "game/core/Random.h"
#include "game/ecs/GameComponents.h"
#include "game/ecs/animation/MovementAnimationSystem.h"
#include "game/ecs/factories/GameEntityFactory.h"
#include "game/ecs/factories/PlayerFactory.h"
#include "game/ecs/factories/WildPokemonFactory.h"

namespace
{
    constexpr Vec2f kPosition{250.f, 280.f};
    constexpr float kWildSpeed = 60.f; // the old world's wander speed

    struct Fixture
    {
        // The old entries and the new files are in separate databases, because
        // both call the fox's clips "fox".
        Fixture() : oldAssets(config()), newAssets(config()), prefabs(loadPrefabs()) {}

        static EngineConfig config()
        {
            EngineConfig config; // no asset root: the images aren't in the fixtures
            config.tileSize = 128;
            return config;
        }

        PrefabLibrary loadPrefabs()
        {
            GameAssets::registerSections(oldAssets);
            TestAssets::load(oldAssets, {"creatures/old_creatures.json"});
            oldAssets.finalize();
            GameAssets::registerSections(newAssets);
            TestAssets::load(newAssets, {"creatures", "scripts"}); // scripts: the items
            newAssets.finalize();
            registerEngineComponents(components);
            registerGameComponents(components, random);

            auto library = PrefabLibrary::load(TestAssets::fixture("creatures/prefabs"), JsonMetadataSource{},
                                               components, newAssets);
            const std::string first = library.ok() ? "" : library.error().front();
            REQUIRE_MESSAGE(library.ok(), first);
            return std::move(library.value());
        }

        EntityID spawn(const std::string &prefab)
        {
            const auto entity = prefabs.spawn(registry, prefab, kPosition);
            REQUIRE(entity.ok());
            return entity.value();
        }

        // The same components with the same values.
        void checkSame(EntityID expected, EntityID actual) const
        {
            const EntityCompare::Pair pair{registry, expected, registry, actual};
            EntityCompare::checkSameComponents(pair);
            EntityCompare::checkSameValues(pair);
        }

        // The old entities start on "walk", AnimationComponent's default, until
        // the first update; the prefabs name "idle" themselves.
        void checkSameClip(EntityID expected, EntityID actual)
        {
            MovementAnimationSystem::update(registry);
            CHECK(registry.get<AnimationComponent>(actual)->currentAnimation == "idle");
            CHECK(registry.get<AnimationComponent>(expected)->currentAnimation == "idle");
        }

        AssetDatabase oldAssets;
        AssetDatabase newAssets;
        Random random{1};
        ComponentRegistry components;
        PrefabLibrary prefabs; // after the members loadPrefabs() fills and it refers to
        Registry registry;
    };
}

TEST_SUITE("CreaturePrefabs")
{
    TEST_CASE("the player prefab gives what makePlayer gives")
    {
        Fixture f;
        const EntityID expected = makePlayer(f.registry, makeGameEntityFactory(f.oldAssets), kPosition.x, kPosition.y,
                                             128.f, 1.5f);
        const EntityID actual = f.spawn("characters/player");
        f.checkSame(expected, actual);
        CHECK(f.registry.get<InventoryComponent>(actual)->items.empty());
        f.checkSameClip(expected, actual);
    }

    TEST_CASE("the Bulbasaur prefab gives what makeWildPokemon gives")
    {
        Fixture f;
        const EntityID expected = makeWildPokemon(f.registry, 1, 5, kPosition.x, kPosition.y,
                                                  makeGameEntityFactory(f.oldAssets), kWildSpeed);
        const EntityID actual = f.spawn("creatures/bulbasaur");
        f.checkSame(expected, actual);
        f.checkSameClip(expected, actual);
    }

    TEST_CASE("the Charmander prefab gives what makeWildPokemon gives, with the same picture")
    {
        Fixture f;
        const EntityID expected = makeWildPokemon(f.registry, 4, 5, kPosition.x, kPosition.y,
                                                  makeGameEntityFactory(f.oldAssets), kWildSpeed);
        const EntityID actual = f.spawn("creatures/charmander");
        f.checkSame(expected, actual);
        EntityCompare::checkSamePicture({f.registry, expected, f.registry, actual});
    }

    TEST_CASE("a placement can set a creature's level and tiles, like the arguments of makeWildPokemon")
    {
        Fixture f;
        const EntityID expected =
            makeWildPokemon(f.registry, 1, 8, kPosition.x, kPosition.y, makeGameEntityFactory(f.oldAssets),
                            kWildSpeed, {TileCoord{1, 2}, TileCoord{2, 2}});
        const auto overrides = nlohmann::json::parse(
            R"({"creature": {"level": [8, 8]}, "wander": {"allowedTiles": [[1, 2], [2, 2]]}})");
        const auto defs = f.prefabs.compile("creatures/bulbasaur", overrides, "entities[0]");
        REQUIRE(defs.ok());
        const EntityID actual = f.prefabs.spawn(f.registry, defs.value(), kPosition);
        f.checkSame(expected, actual);
    }

    TEST_CASE("the fox stands still and is animated without a direction")
    {
        Fixture f;
        const EntityID fox = f.spawn("characters/fox");
        CHECK_FALSE(f.registry.has<DirectionComponent>(fox));
        CHECK_FALSE(f.registry.has<VelocityComponent>(fox));
        AnimationSystem system(f.newAssets);
        system.update(f.registry, 0.15f); // a frame lasts 0.1 s
        CHECK(f.registry.get<AnimationComponent>(fox)->currentFrame == 1);
    }

    TEST_CASE("the pickup is a template that needs an item and doesn't block")
    {
        Fixture f;
        CHECK_FALSE(f.prefabs.spawn(f.registry, "items/pickup", kPosition).ok());

        const auto overrides = nlohmann::json::parse(
            R"({"sprite": {"sheet": "pokemon", "frame": "charmander"}, "worldItem": {"item": "potion"}})");
        const auto defs = f.prefabs.compile("items/pickup", overrides, "entities[0]");
        REQUIRE(defs.ok());
        const EntityID pickup = f.prefabs.spawn(f.registry, defs.value(), kPosition);
        const auto &item = *f.registry.get<WorldItemComponent>(pickup);
        CHECK(item.itemId == "potion");
        CHECK(item.quantity == 1);
        const auto &box = *f.registry.get<CollisionComponent>(pickup);
        CHECK_FALSE(box.solid); // else the player could never touch it
        CHECK(box.width == 64.f);

        const auto missing = f.prefabs.compile("items/pickup", nlohmann::json::object(), "entities[0]");
        REQUIRE_FALSE(missing.ok());
        REQUIRE(missing.error().size() == 1);
        CHECK(missing.error().front() == "entities[0].components.worldItem.item: required key is missing");
    }
}
