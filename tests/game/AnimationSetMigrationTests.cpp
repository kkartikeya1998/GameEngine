// The Politoed, Bulbasaur and fox animation sets, and prefabs that play them,
// must look the same as the PmdAnimation and Animation entries they replace.
// fixtures/creatures/old_creatures.json is a copy of the old entries in
// characters.json and species.json. Old and new are loaded into separate
// databases, because both call the fox's clips "fox".
#include <doctest/doctest.h>

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "TestAssets.h"
#include "engine/assets/metadata/DirectionNaming.h"
#include "engine/ecs/EngineComponents.h"
#include "engine/ecs/EntityFactory.h"
#include "engine/ecs/PrefabLibrary.h"
#include "engine/ecs/components/AnimationComponent.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/DirectionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/SpriteFrameComponent.h"
#include "engine/ecs/systems/AnimationSystem.h"
#include "game/content/metadata/PmdAnimationSetMetadata.h"
#include "game/core/Random.h"
#include "game/ecs/GameComponents.h"
#include "game/ecs/animation/PmdClipResolver.h"
#include "game/ecs/factories/GameEntityFactory.h"
#include "game/ecs/graphics/SpriteDepth.h"

namespace
{
    constexpr Vec2f kPosition{250.f, 280.f};
    constexpr Direction kDirections[] = {Direction::UP,   Direction::UP_RIGHT,  Direction::RIGHT,
                                         Direction::DOWN, Direction::DOWN_RIGHT, Direction::DOWN_LEFT,
                                         Direction::LEFT, Direction::UP_LEFT,   Direction::NONE};

    struct Fixture
    {
        Fixture() : oldAssets(config()), newAssets(config())
        {
            GameAssets::registerSections(oldAssets);
            oldAssets.loadFile(TestAssets::fixture("creatures/old_creatures.json"), JsonMetadataSource{});
            oldAssets.finalize();
            GameAssets::registerSections(newAssets); // the items and interactions a prefab may name
            newAssets.loadFolder(TestAssets::fixture("creatures"), JsonMetadataSource{});
            newAssets.finalize();
            registerEngineComponents(components);
            registerGameComponents(components, random);
        }

        static EngineConfig config()
        {
            EngineConfig config; // no asset root: the images aren't in the fixtures
            config.tileSize = 128;
            return config;
        }

        const AnimationSet &newSet(const std::string &id) const
        {
            const AnimationSet *set = newAssets.find<AnimationSet>(id);
            REQUIRE(set != nullptr);
            return *set;
        }

        EntityID spawnOld(const std::string &archetype)
        {
            const EntityID entity = registry.create();
            REQUIRE(makeGameEntityFactory(oldAssets)
                        .populate(registry, entity, archetype, kPosition.x, kPosition.y, RenderLayer::Characters)
                        .ok());
            registry.add<DirectionComponent>(entity, Direction::DOWN);
            return entity;
        }

        EntityID spawnNew(const std::string &prefab)
        {
            const auto library = PrefabLibrary::load(TestAssets::fixture("creatures/prefabs"), JsonMetadataSource{},
                                                     components, newAssets);
            const std::string first = library.ok() ? "" : library.error().front();
            REQUIRE_MESSAGE(library.ok(), first);
            const auto entity = library.value().spawn(registry, prefab, kPosition);
            REQUIRE(entity.ok());
            // The fox never turns, so its prefab gives it no direction. These tests turn it.
            if (!registry.has<DirectionComponent>(entity.value()))
                registry.add<DirectionComponent>(entity.value(), Direction::DOWN);
            return entity.value();
        }

        float depth(EntityID e) const
        {
            return spriteDepth(*registry.get<SpriteAssetComponent>(e), *registry.get<PositionComponent>(e),
                               registry.get<CollisionComponent>(e));
        }

        // Every clip, direction and frame of the old PMD set.
        void checkSamePmdSet(const std::string &oldId, const std::string &newId) const
        {
            const auto *oldSet = oldAssets.find<PmdAnimationSetMetadata>(oldId);
            REQUIRE(oldSet != nullptr);
            const AnimationSet &set = newSet(newId);
            CHECK(set.clips.size() == oldSet->clips.size());

            const ClipResolver resolve = PmdClipResolver::make(oldAssets);
            for (const auto &[name, unused] : oldSet->clips)
            {
                CAPTURE(name);
                const auto oldClip = resolve(oldId, name);
                REQUIRE(oldClip.has_value());
                REQUIRE(set.clips.contains(name));
                const AnimationSet::Clip &clip = set.clips.at(name);
                CHECK(clip.imagePath == oldClip->texturePath);
                CHECK(clip.frameSize.x == oldClip->frameWidth);
                CHECK(clip.loop == oldClip->loop);
                REQUIRE(clip.frameCount() == oldClip->frameCountAt(Direction::DOWN));
                for (int frame = 0; frame < clip.frameCount(); ++frame)
                {
                    CHECK(clip.duration(frame) == doctest::Approx(oldClip->frameDurationAt(frame)));
                    for (const Direction direction : kDirections)
                        CHECK(clip.frameRect(direction, frame) == oldClip->frameRectAt(direction, frame));
                }
            }
        }

        // Spawns both, then plays `clips` in every one of `directions` side by side.
        void checkSameInTheWorld(const std::string &archetype, const std::string &prefab,
                                 const std::vector<std::string> &clips, const std::vector<Direction> &directions)
        {
            const EntityID oldEntity = spawnOld(archetype);
            const EntityID newEntity = spawnNew(prefab);

            const auto &oldSprite = *registry.get<SpriteAssetComponent>(oldEntity);
            const auto &newSprite = *registry.get<SpriteAssetComponent>(newEntity);
            CHECK(newSprite.renderScale == oldSprite.renderScale);
            CHECK(newSprite.layer == oldSprite.layer);
            CHECK(depth(newEntity) == doctest::Approx(depth(oldEntity)));

            const auto &oldBox = *registry.get<CollisionComponent>(oldEntity);
            const auto *newBox = registry.get<CollisionComponent>(newEntity);
            REQUIRE(newBox != nullptr);
            CHECK(newBox->offsetX == oldBox.offsetX);
            CHECK(newBox->offsetY == oldBox.offsetY);
            CHECK(newBox->width == oldBox.width);
            CHECK(newBox->height == oldBox.height);
            CHECK(newBox->solid == oldBox.solid);

            // One world and one system per database.
            Registry oldWorld;
            Registry newWorld;
            const EntityID oldPlayer = copyAnimated(oldEntity, oldWorld);
            const EntityID newPlayer = copyAnimated(newEntity, newWorld);
            AnimationSystem oldSystem(oldAssets, PmdClipResolver::make(oldAssets));
            AnimationSystem newSystem(newAssets);
            for (const std::string &clip : clips)
                for (const Direction direction : directions)
                {
                    CAPTURE(clip);
                    CAPTURE(toString(direction));
                    for (Registry *world : {&oldWorld, &newWorld})
                    {
                        const EntityID player = world == &oldWorld ? oldPlayer : newPlayer;
                        world->get<DirectionComponent>(player)->facing = direction;
                        *world->get<AnimationComponent>(player) = restarted(*world->get<AnimationComponent>(player), clip);
                    }
                    for (int step = 0; step < 150; ++step)
                    {
                        // Between two ticks, so rounding can't move a frame change to another step.
                        const float dt = step == 0 ? 0.5f / 60.f : 1.f / 60.f;
                        oldSystem.update(oldWorld, dt);
                        newSystem.update(newWorld, dt);
                        const auto &oldFrame = *oldWorld.get<SpriteFrameComponent>(oldPlayer);
                        const auto &newFrame = *newWorld.get<SpriteFrameComponent>(newPlayer);
                        REQUIRE(newFrame.texturePath == oldFrame.texturePath);
                        REQUIRE(newFrame.textureRect == oldFrame.textureRect);
                        REQUIRE(newFrame.sourceTileSize == oldFrame.sourceTileSize);
                        REQUIRE(newWorld.get<AnimationComponent>(newPlayer)->finished ==
                                oldWorld.get<AnimationComponent>(oldPlayer)->finished);
                    }
                }
        }

        static AnimationComponent restarted(const AnimationComponent &animation, const std::string &clip)
        {
            AnimationComponent fresh(clip);
            fresh.clipSet = animation.clipSet;
            return fresh;
        }

        EntityID copyAnimated(EntityID from, Registry &to) const
        {
            const EntityID entity = to.create();
            to.add<SpriteAssetComponent>(entity, *registry.get<SpriteAssetComponent>(from));
            to.add<SpriteFrameComponent>(entity, *registry.get<SpriteFrameComponent>(from));
            to.add<DirectionComponent>(entity, *registry.get<DirectionComponent>(from));
            to.add<AnimationComponent>(entity, *registry.get<AnimationComponent>(from));
            return entity;
        }

        AssetDatabase oldAssets;
        AssetDatabase newAssets;
        Random random{1};
        ComponentRegistry components;
        Registry registry;
    };
}

TEST_SUITE("AnimationSetMigration")
{
    TEST_CASE("the Politoed set equals the old one, with run as a copy of walk at speed 2")
    {
        Fixture f;
        f.checkSamePmdSet("player", "politoed");
        CHECK(f.newSet("politoed").clips.contains("run"));
    }

    TEST_CASE("the Bulbasaur set equals the old one")
    {
        Fixture f;
        f.checkSamePmdSet("species1", "bulbasaur");
    }

    TEST_CASE("the fox set equals the old packed strips")
    {
        Fixture f;
        const AnimationSet &set = f.newSet("fox");
        CHECK(set.clips.size() == f.oldAssets.repository<AnimationAssetMetadata>().size());
        for (const auto &[name, clip] : set.clips)
        {
            CAPTURE(name);
            const AnimationAssetMetadata *oldClip = f.oldAssets.findAnimation("fox_" + name);
            REQUIRE(oldClip != nullptr);
            CHECK(clip.imagePath == oldClip->texturePath);
            CHECK(clip.loop == oldClip->loop);
            for (const auto &[direction, strip] : oldClip->directions)
                CHECK(clip.frameCount() == strip.frameCount);
            for (int frame = 0; frame < clip.frameCount(); ++frame)
            {
                CHECK(clip.duration(frame) == doctest::Approx(oldClip->frameDuration));
                for (const Direction direction : kDirections)
                    CHECK(clip.frameRect(direction, frame) == oldClip->frameRect(toString(direction), frame));
            }
        }
    }

    TEST_CASE("prefabs with an animation look, collide and play like the old entities")
    {
        Fixture f;
        const std::vector<Direction> all(std::begin(kDirections), std::end(kDirections));
        SUBCASE("Bulbasaur")
        {
            f.checkSameInTheWorld("species1", "creatures/bulbasaur", {"idle", "walk", "attack", "sleep", "hurt", "faint"}, all);
        }
        SUBCASE("Politoed")
        {
            f.checkSameInTheWorld("player", "characters/player", {"idle", "walk", "run", "attack", "sleep", "hurt"}, all);
        }
        SUBCASE("fox")
        {
            // Not the diagonals: the old fox froze on the first frame of "down"
            // there, the new one plays "down".
            f.checkSameInTheWorld("fox", "characters/fox", {"idle", "walk"},
                                  {Direction::DOWN, Direction::RIGHT, Direction::UP, Direction::LEFT});
        }
    }
}
