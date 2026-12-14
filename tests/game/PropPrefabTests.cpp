// The example props of docs/assets/FORMAT.md §9, as prefabs and as the
// archetypes they replace, must look and collide the same in the world.
// fixtures/props/old_objects.json is a copy of their entries in objects.json.
#include <doctest/doctest.h>

#include <string>

#include "engine/assets/AssetDatabase.h"
#include "engine/assets/source/JsonMetadataSource.h"
#include "engine/core/EngineConfig.h"
#include "engine/ecs/EngineComponents.h"
#include "engine/ecs/EntityFactory.h"
#include "engine/ecs/PrefabLibrary.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/SpriteFrameComponent.h"
#include "game/ecs/graphics/SpriteDepth.h"

namespace
{
    constexpr Vec2f kPosition{250.f, 280.f};

    struct Fixture
    {
        Fixture() : assets(config())
        {
            const std::filesystem::path root = std::filesystem::path(GAME_TEST_FIXTURES_DIR) / "props";
            assets.loadFile(root / "old_objects.json", JsonMetadataSource{});
            assets.loadFolder(root, JsonMetadataSource{});
            assets.finalize();
            registerEngineComponents(components);
        }

        static EngineConfig config()
        {
            EngineConfig config; // no asset root: the image isn't in the fixtures
            config.tileSize = 128;
            return config;
        }

        EntityID spawnOld(const std::string &archetype)
        {
            const EntityID entity = registry.create();
            REQUIRE(EntityFactory(assets)
                        .populate(registry, entity, archetype, kPosition.x, kPosition.y, RenderLayer::Characters)
                        .ok());
            return entity;
        }

        EntityID spawnNew(const std::string &prefab)
        {
            const auto library = PrefabLibrary::load(std::filesystem::path(GAME_TEST_FIXTURES_DIR) / "props" / "prefabs",
                                                     JsonMetadataSource{}, components, assets);
            const std::string first = library.ok() ? "" : library.error().front();
            REQUIRE_MESSAGE(library.ok(), first);
            const auto entity = library.value().spawn(registry, prefab, kPosition);
            REQUIRE(entity.ok());
            return entity.value();
        }

        float depth(EntityID e) const
        {
            return spriteDepth(*registry.get<SpriteAssetComponent>(e), *registry.get<PositionComponent>(e),
                               registry.get<CollisionComponent>(e));
        }

        void checkSameSprite(EntityID oldEntity, EntityID newEntity) const
        {
            const auto &oldFrame = *registry.get<SpriteFrameComponent>(oldEntity);
            const auto *newFrame = registry.get<SpriteFrameComponent>(newEntity);
            REQUIRE(newFrame != nullptr);
            CHECK(newFrame->texturePath == oldFrame.texturePath);
            CHECK(newFrame->textureRect == oldFrame.textureRect);
            CHECK(newFrame->sourceTileSize == oldFrame.sourceTileSize);

            const auto &oldAsset = *registry.get<SpriteAssetComponent>(oldEntity);
            const auto &newAsset = *registry.get<SpriteAssetComponent>(newEntity);
            CHECK(newAsset.renderScale == oldAsset.renderScale);
            CHECK(newAsset.layer == oldAsset.layer);

            CHECK(registry.get<PositionComponent>(newEntity)->x == registry.get<PositionComponent>(oldEntity)->x);
            CHECK(registry.get<PositionComponent>(newEntity)->y == registry.get<PositionComponent>(oldEntity)->y);
            CHECK(depth(newEntity) == doctest::Approx(depth(oldEntity)));
        }

        void checkSameCollider(EntityID oldEntity, EntityID newEntity) const
        {
            const auto &oldBox = *registry.get<CollisionComponent>(oldEntity);
            const auto *newBox = registry.get<CollisionComponent>(newEntity);
            REQUIRE(newBox != nullptr);
            CHECK(newBox->offsetX == oldBox.offsetX);
            CHECK(newBox->offsetY == oldBox.offsetY);
            CHECK(newBox->width == oldBox.width);
            CHECK(newBox->height == oldBox.height);
            CHECK(newBox->solid == oldBox.solid);
        }

        AssetDatabase assets;
        ComponentRegistry components;
        Registry registry;
    };
}

TEST_SUITE("PropPrefabs")
{
    TEST_CASE("the tree prefab equals the old tree")
    {
        Fixture f;
        const EntityID oldTree = f.spawnOld("SS_Object_TreeMedium");
        const EntityID newTree = f.spawnNew("props/tree_medium");
        f.checkSameSprite(oldTree, newTree);
        f.checkSameCollider(oldTree, newTree);
        CHECK(f.depth(newTree) == 260.f); // 40 image pixels above its position, at half size
    }

    TEST_CASE("the banner prefab equals the old banner")
    {
        Fixture f;
        const EntityID oldBanner = f.spawnOld("SS_Object_BlueBanner");
        const EntityID newBanner = f.spawnNew("props/blue_banner");
        f.checkSameSprite(oldBanner, newBanner);
        f.checkSameCollider(oldBanner, newBanner);
    }

    TEST_CASE("the bush prefab looks like the old bush but has no collider")
    {
        Fixture f;
        const EntityID oldBush = f.spawnOld("SS_Object_BushesLarge");
        const EntityID newBush = f.spawnNew("props/bushes_large");
        f.checkSameSprite(oldBush, newBush); // the same depth, without the 0x0 collider
        CHECK_FALSE(f.registry.has<CollisionComponent>(newBush));
    }
}

TEST_SUITE("SpriteDepth")
{
    TEST_CASE("the sort offset decides when it is set, with or without a collider")
    {
        SpriteAssetComponent sprite("s", RenderLayer::Characters);
        sprite.sortOffset = -8.f;
        const CollisionComponent box(0.f, 30.f, 10.f, 10.f);
        CHECK(spriteDepth(sprite, {5.f, 100.f}, nullptr) == 92.f);
        CHECK(spriteDepth(sprite, {5.f, 100.f}, &box) == 92.f);
    }

    TEST_CASE("without a sort offset the collider's bottom decides, then the position")
    {
        const SpriteAssetComponent sprite("s", RenderLayer::Characters);
        const CollisionComponent box(0.f, 30.f, 10.f, 10.f);
        CHECK(spriteDepth(sprite, {5.f, 100.f}, &box) == 130.f);
        CHECK(spriteDepth(sprite, {5.f, 100.f}, nullptr) == 100.f);
    }
}
