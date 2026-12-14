// The player, wild creature, fox and pickup prefabs of fixtures/creatures/.
// The player and the creatures must get the components and values that
// makePlayer and makeWildPokemon give them. How their animations play is
// compared in AnimationSetMigrationTests.cpp.
#include <doctest/doctest.h>

#include <string>
#include <typeinfo>
#include <utility>

#include "TestAssets.h"
#include "engine/ecs/EngineComponents.h"
#include "engine/ecs/EntityFactory.h"
#include "engine/ecs/PrefabLibrary.h"
#include "engine/ecs/components/AnimationComponent.h"
#include "engine/ecs/components/CameraComponent.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/DirectionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/SpriteFrameComponent.h"
#include "engine/ecs/components/VelocityComponent.h"
#include "engine/ecs/systems/AnimationSystem.h"
#include "game/core/GameConfig.h"
#include "game/core/Random.h"
#include "game/ecs/GameComponents.h"
#include "game/ecs/animation/FloatingTextComponent.h"
#include "game/ecs/animation/MovementAnimationSystem.h"
#include "game/ecs/factories/GameEntityFactory.h"
#include "game/ecs/factories/PlayerFactory.h"
#include "game/ecs/factories/WildPokemonFactory.h"
#include "game/ecs/graphics/SpriteDepth.h"
#include "game/ecs/graphics/TextRenderComponent.h"
#include "game/ecs/health/HealthComponent.h"
#include "game/ecs/interaction/InteractableComponent.h"
#include "game/ecs/interaction/WorldItemComponent.h"
#include "game/ecs/inventory/InventoryComponent.h"
#include "game/ecs/lifetime/LifetimeComponent.h"
#include "game/ecs/movement/FreeMovementComponent.h"
#include "game/ecs/movement/MovementCapabilityComponent.h"
#include "game/ecs/movement/MovementStateComponent.h"
#include "game/ecs/npc/TileRestrictionComponent.h"
#include "game/ecs/npc/WanderAIComponent.h"
#include "game/ecs/npc/WildSpawnComponent.h"
#include "game/ecs/player/PlayerControlComponent.h"

namespace
{
    constexpr Vec2f kPosition{250.f, 280.f};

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

        template <typename... Ts>
        void checkSamePresence(EntityID expected, EntityID actual) const
        {
            const auto check = [](const char *component, bool inExpected, bool inActual)
            {
                CAPTURE(component);
                CHECK(inActual == inExpected);
            };
            (check(typeid(Ts).name(), registry.has<Ts>(expected), registry.has<Ts>(actual)), ...);
        }

        // Over every component of the engine and the game.
        void checkSameComponents(EntityID expected, EntityID actual) const
        {
            checkSamePresence<PositionComponent, VelocityComponent, DirectionComponent, CollisionComponent,
                              SpriteAssetComponent, SpriteFrameComponent, AnimationComponent, CameraComponent,
                              FreeMovementComponent, MovementCapabilityComponent, MovementStateComponent,
                              WanderAIComponent, TileRestrictionComponent, WildSpawnComponent,
                              InteractableComponent, WorldItemComponent, InventoryComponent, HealthComponent,
                              PlayerControlComponent, FloatingTextComponent, TextRenderComponent,
                              LifetimeComponent>(expected, actual);
        }

        // Position, box, sprite and the state of something that stands still.
        void checkSameBody(EntityID expected, EntityID actual) const
        {
            const auto &oldPosition = *registry.get<PositionComponent>(expected);
            const auto &newPosition = *registry.get<PositionComponent>(actual);
            CHECK(newPosition.x == oldPosition.x);
            CHECK(newPosition.y == oldPosition.y);

            const auto &oldBox = *registry.get<CollisionComponent>(expected);
            const auto &newBox = *registry.get<CollisionComponent>(actual);
            CHECK(newBox.offsetX == oldBox.offsetX);
            CHECK(newBox.offsetY == oldBox.offsetY);
            CHECK(newBox.width == oldBox.width);
            CHECK(newBox.height == oldBox.height);
            CHECK(newBox.solid == oldBox.solid);

            const auto &oldSprite = *registry.get<SpriteAssetComponent>(expected);
            const auto &newSprite = *registry.get<SpriteAssetComponent>(actual);
            CHECK(newSprite.renderScale == oldSprite.renderScale);
            CHECK(newSprite.layer == oldSprite.layer);
            CHECK(spriteDepth(newSprite, newPosition, &newBox) ==
                  doctest::Approx(spriteDepth(oldSprite, oldPosition, &oldBox)));

            const auto &oldVelocity = *registry.get<VelocityComponent>(expected);
            const auto &newVelocity = *registry.get<VelocityComponent>(actual);
            CHECK(newVelocity.vx == oldVelocity.vx);
            CHECK(newVelocity.vy == oldVelocity.vy);
            CHECK(registry.get<DirectionComponent>(actual)->facing ==
                  registry.get<DirectionComponent>(expected)->facing);
            CHECK(registry.get<MovementStateComponent>(actual)->current ==
                  registry.get<MovementStateComponent>(expected)->current);
        }

        // The old entities start on "walk", AnimationComponent's default, until
        // the first update; the prefabs name "idle" themselves.
        void checkSameClip(EntityID expected, EntityID actual)
        {
            MovementAnimationSystem::update(registry);
            CHECK(registry.get<AnimationComponent>(actual)->currentAnimation == "idle");
            CHECK(registry.get<AnimationComponent>(expected)->currentAnimation == "idle");
        }

        void checkSameCreature(EntityID expected, EntityID actual) const
        {
            checkSameComponents(expected, actual);
            checkSameBody(expected, actual);
            const auto &oldAI = *registry.get<WanderAIComponent>(expected);
            const auto &newAI = *registry.get<WanderAIComponent>(actual);
            CHECK(newAI.wanderSpeed == oldAI.wanderSpeed);
            CHECK(newAI.state == oldAI.state);
            CHECK(newAI.stateTimer == oldAI.stateTimer);
            const auto &oldWild = *registry.get<WildSpawnComponent>(expected);
            const auto &newWild = *registry.get<WildSpawnComponent>(actual);
            CHECK(newWild.speciesId == oldWild.speciesId);
            CHECK(newWild.level == oldWild.level);
        }

        GameConfig gameConfig;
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
                                             f.gameConfig.playerSpeed, f.gameConfig.playerSprintMultiplier);
        const EntityID actual = f.spawn("characters/player");
        f.checkSameComponents(expected, actual);
        f.checkSameBody(expected, actual);

        const auto &oldMovement = *f.registry.get<FreeMovementComponent>(expected);
        const auto &newMovement = *f.registry.get<FreeMovementComponent>(actual);
        CHECK(newMovement.speed == oldMovement.speed);
        CHECK(newMovement.sprintMultiplier == oldMovement.sprintMultiplier);
        const auto &oldHealth = *f.registry.get<HealthComponent>(expected);
        const auto &newHealth = *f.registry.get<HealthComponent>(actual);
        CHECK(newHealth.currentHP == oldHealth.currentHP);
        CHECK(newHealth.maxHP == oldHealth.maxHP);
        CHECK(f.registry.get<InventoryComponent>(actual)->items.empty());
        f.checkSameClip(expected, actual);
    }

    TEST_CASE("the Bulbasaur prefab gives what makeWildPokemon gives")
    {
        Fixture f;
        const EntityID expected = makeWildPokemon(f.registry, 1, 5, kPosition.x, kPosition.y,
                                                  makeGameEntityFactory(f.oldAssets), f.gameConfig.wildPokemonSpeed);
        const EntityID actual = f.spawn("creatures/bulbasaur");
        f.checkSameCreature(expected, actual);
        f.checkSameClip(expected, actual);
    }

    TEST_CASE("the Charmander prefab gives what makeWildPokemon gives, with the same picture")
    {
        Fixture f;
        const EntityID expected = makeWildPokemon(f.registry, 4, 5, kPosition.x, kPosition.y,
                                                  makeGameEntityFactory(f.oldAssets), f.gameConfig.wildPokemonSpeed);
        const EntityID actual = f.spawn("creatures/charmander");
        f.checkSameCreature(expected, actual);
        const auto &oldFrame = *f.registry.get<SpriteFrameComponent>(expected);
        const auto &newFrame = *f.registry.get<SpriteFrameComponent>(actual);
        CHECK(newFrame.texturePath == oldFrame.texturePath);
        CHECK(newFrame.textureRect == oldFrame.textureRect);
        CHECK(newFrame.sourceTileSize == oldFrame.sourceTileSize);
    }

    TEST_CASE("a placement can set a creature's level and tiles, like the arguments of makeWildPokemon")
    {
        Fixture f;
        const EntityID expected =
            makeWildPokemon(f.registry, 1, 8, kPosition.x, kPosition.y, makeGameEntityFactory(f.oldAssets),
                            f.gameConfig.wildPokemonSpeed, {TileCoord{1, 2}, TileCoord{2, 2}});
        const auto overrides = nlohmann::json::parse(
            R"({"creature": {"level": [8, 8]}, "wander": {"allowedTiles": [[1, 2], [2, 2]]}})");
        const auto defs = f.prefabs.compile("creatures/bulbasaur", overrides, "entities[0]");
        REQUIRE(defs.ok());
        const EntityID actual = f.prefabs.spawn(f.registry, defs.value(), kPosition);
        f.checkSameCreature(expected, actual);
        const bool sameTiles = f.registry.get<TileRestrictionComponent>(actual)->allowedTiles ==
                               f.registry.get<TileRestrictionComponent>(expected)->allowedTiles;
        CHECK(sameTiles);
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
