// Tests for MoveEffectSystem and poseTowards (pokemon_rpg/ecs/graphics/): the art
// of what a move throws. fixtures/move_effects/: the wave move "splash", whose
// "travel" is the set fx/splash (frames of 32 x 16, the clip is frames 1 and 2).
#include <doctest/doctest.h>

#include <memory>

#include "TestAssets.h"
#include "engine/assets/metadata/AnimationSet.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/AnimationComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/SpriteFrameComponent.h"
#include "engine/ecs/systems/AnimationSystem.h"
#include "pokemon_rpg/content/metadata/MoveMetadata.h"
#include "pokemon_rpg/ecs/battle/WaveComponent.h"
#include "pokemon_rpg/ecs/graphics/EffectPoseComponent.h"
#include "pokemon_rpg/ecs/graphics/MoveEffectSystem.h"

namespace pokemon_rpg
{
using engine::AnimationComponent;
using engine::AnimationSet;
using engine::AnimationSystem;
using engine::EntityID;
using engine::IntRect;
using engine::PositionComponent;
using engine::Registry;
using engine::RenderLayer;
using engine::SpriteAssetComponent;
using engine::SpriteFrameComponent;
using engine::Vec2f;

namespace
{
    struct Fixture
    {
        std::unique_ptr<engine::AssetDatabase> assets = TestAssets::makeAssets({"creatures", "move_effects"});
        Registry registry;

        EntityID wave(const char *move, Vec2f dir)
        {
            const EntityID id = registry.create();
            registry.add<PositionComponent>(id, 100.f, 100.f);
            WaveComponent wave;
            wave.move = assets->handle<MoveMetadata>(move);
            wave.dir = dir;
            wave.shape = WaveShape{200.f, 400.f, 96.f, 16.f};
            wave.z = 12.f;
            registry.add<WaveComponent>(id, wave);
            return id;
        }
    };
}

TEST_SUITE("MoveEffect")
{
    TEST_CASE("art turns with the aim on the right side, from up to down, and is mirrored on the left (D160)")
    {
        constexpr float d = 0.70710678f;
        struct Case
        {
            Vec2f dir;
            float rotation;
            bool mirrored;
        };
        for (const Case &c : {Case{{1.f, 0.f}, 0.f, false}, Case{{0.f, -1.f}, -90.f, false},
                              Case{{0.f, 1.f}, 90.f, false}, Case{{d, -d}, -45.f, false},
                              Case{{-1.f, 0.f}, 0.f, true}, Case{{-d, -d}, -45.f, true}, Case{{-d, d}, 45.f, true}})
        {
            CAPTURE(c.dir.x);
            CAPTURE(c.dir.y);
            const EffectPoseComponent pose = poseTowards(c.dir, 5.f);
            CHECK(pose.rotation == doctest::Approx(c.rotation));
            CHECK(pose.mirrored == c.mirrored);
            CHECK(pose.z == 5.f);
        }
    }

    TEST_CASE("a wave gets its move's travel clip, towards where it goes, and keeps it")
    {
        Fixture f;
        const EntityID wave = f.wave("splash", {-1.f, 0.f});
        MoveEffectSystem::update(f.registry, *f.assets);

        const auto *sprite = f.registry.get<SpriteAssetComponent>(wave);
        REQUIRE(sprite != nullptr);
        CHECK(sprite->assetId == "fx/splash");
        CHECK(sprite->layer == RenderLayer::Characters);
        CHECK(sprite->renderScale == f.assets->find<AnimationSet>("fx/splash")->scale);
        CHECK(sprite->sortOffset == 24.f);
        REQUIRE(f.registry.has<EffectPoseComponent>(wave));
        CHECK(f.registry.get<EffectPoseComponent>(wave)->mirrored);
        CHECK(f.registry.get<EffectPoseComponent>(wave)->z == 12.f);

        AnimationSystem animation(*f.assets);
        animation.update(f.registry, 0.f);
        CHECK(f.registry.get<SpriteFrameComponent>(wave)->textureRect == IntRect{{32, 0}, {32, 16}});
        animation.update(f.registry, 0.15f);
        MoveEffectSystem::update(f.registry, *f.assets); // doesn't start it again
        CHECK(f.registry.get<AnimationComponent>(wave)->currentFrame == 1);
        animation.update(f.registry, 1.f);
        CHECK(f.registry.get<SpriteFrameComponent>(wave)->textureRect == IntRect{{64, 0}, {32, 16}}); // held
    }

    TEST_CASE("a wave whose move has no effect gets no sprite")
    {
        Fixture f;
        const EntityID plain = f.wave("tackle", {1.f, 0.f});
        MoveEffectSystem::update(f.registry, *f.assets);
        CHECK_FALSE(f.registry.has<SpriteAssetComponent>(plain));
    }
}

} // namespace pokemon_rpg
