// Tests for FaintEffect (pokemon_rpg/ecs/graphics/FaintEffect.h, D176): the picture of a
// beaten Pokemon, hurt and blinking. The sets come from fixtures/jump_clip/: "hopper" has
// "hurt", "walker" doesn't. When one is made: BattleDirectorTests.
#include <doctest/doctest.h>

#include <memory>
#include <string>
#include <variant>

#include "TestAssets.h"
#include "engine/assets/AssetDatabase.h"
#include "engine/assets/metadata/AnimationSet.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/AnimationComponent.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/DirectionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/SpriteFrameComponent.h"
#include "engine/ecs/systems/AnimationSystem.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"
#include "pokemon_rpg/ecs/battle/CreatureComponent.h"
#include "pokemon_rpg/ecs/battle/HealthBarComponent.h"
#include "pokemon_rpg/ecs/graphics/FaintEffect.h"
#include "pokemon_rpg/ecs/graphics/OneShotEffect.h"
#include "pokemon_rpg/ecs/health/HealthComponent.h"
#include "pokemon_rpg/ecs/lifetime/LifetimeComponent.h"
#include "pokemon_rpg/ecs/lifetime/LifetimeSystem.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"

namespace pokemon_rpg
{
using engine::AnimationComponent;
using engine::AnimationSet;
using engine::CollisionComponent;
using engine::Direction;
using engine::DirectionComponent;
using engine::EntityID;
using engine::IntRect;
using engine::PositionComponent;
using engine::Registry;
using engine::RenderLayer;
using engine::SpriteAssetComponent;
using engine::SpriteFrameComponent;

namespace
{
    struct Fixture
    {
        std::unique_ptr<engine::AssetDatabase> assets = TestAssets::makeAssets({"jump_clip"});
        BattleConfig config; // 0.2 s hurt, then 0.12 s for each part of a blink
        Registry registry;

        // A bird that hovers over a rock and looks left, with all that a fighter has.
        EntityID bird(const std::string &set)
        {
            const EntityID id = registry.create();
            registry.add<PositionComponent>(id, 100.f, 200.f);
            registry.add<CollisionComponent>(id, 0.f, 0.f, 16.f, 10.f);
            registry.add<DirectionComponent>(id, Direction::LEFT);
            ElevationComponent elevation;
            elevation.z = 20.f;
            elevation.floor = Floor{12.f, 190.f};
            elevation.mode = Hovering{20.f, 0.3f};
            registry.add<ElevationComponent>(id, elevation);
            SpriteAssetComponent sprite{set, RenderLayer::Characters, 1.5f};
            sprite.sortOffset = 3.f;
            registry.add<SpriteAssetComponent>(id, sprite);
            registry.add<SpriteFrameComponent>(id, "old", "old.png", IntRect{{4, 8}, {32, 32}}, 32);
            registry.add<AnimationComponent>(id, "walk");
            registry.add<CreatureComponent>(id);
            registry.add<CombatantComponent>(id);
            registry.add<HealthComponent>(id, 0, 10);
            registry.add<HealthBarComponent>(id);
            return id;
        }
    };
}

TEST_SUITE("FaintEffect")
{
    TEST_CASE("the picture looks as the Pokemon did, where it was, in its hurt clip, and is nothing else")
    {
        Fixture f;
        const EntityID bird = f.bird("hopper");
        const EntityID picture = FaintEffect::spawn(f.registry, *f.assets, bird, f.config);
        REQUIRE(picture != engine::NullEntity);
        const engine::AABB box = f.registry.get<CollisionComponent>(bird)->resolve(100.f, 200.f);
        f.registry.destroy(bird); // as a wild one is right after

        CHECK(f.registry.get<PositionComponent>(picture)->x == 100.f);
        CHECK(f.registry.get<PositionComponent>(picture)->y == 200.f);
        const auto *sprite = f.registry.get<SpriteAssetComponent>(picture);
        REQUIRE(sprite != nullptr);
        CHECK(sprite->assetId == "hopper");
        CHECK(sprite->layer == RenderLayer::Characters);
        CHECK(sprite->renderScale == 1.5f);
        CHECK(sprite->sortOffset == 3.f);
        const auto *elevation = f.registry.get<ElevationComponent>(picture); // in the air, over its rock
        REQUIRE(elevation != nullptr);
        CHECK(elevation->z == 20.f);
        CHECK(elevation->floor.z == 12.f);
        REQUIRE(f.registry.has<FaintComponent>(picture));
        CHECK(f.registry.get<FaintComponent>(picture)->footprint.x == box.x);
        CHECK(f.registry.get<FaintComponent>(picture)->footprint.y == box.y);
        CHECK(f.registry.get<FaintComponent>(picture)->footprint.width == 16.f);

        // The first frame of "hurt", to the left.
        engine::AnimationSystem animation(*f.assets);
        animation.update(f.registry, 0.f);
        const AnimationSet::Clip &hurt = f.assets->find<AnimationSet>("hopper")->clips.at("hurt");
        const auto *frame = f.registry.get<SpriteFrameComponent>(picture);
        CHECK(frame->texturePath == hurt.imagePath);
        CHECK(frame->textureRect == hurt.frameRect(Direction::LEFT, 0));
        OneShotEffect::animate(f.registry, animation, 5.f); // a frozen world: it goes on there, and holds its last frame
        CHECK(frame->textureRect == hurt.frameRect(Direction::LEFT, hurt.frameCount() - 1));

        CHECK_FALSE(f.registry.has<CollisionComponent>(picture));
        CHECK_FALSE(f.registry.has<CreatureComponent>(picture));
        CHECK_FALSE(f.registry.has<CombatantComponent>(picture));
        CHECK_FALSE(f.registry.has<HealthComponent>(picture));
        CHECK_FALSE(f.registry.has<HealthBarComponent>(picture));
    }

    TEST_CASE("without a hurt clip it stands, without a set it keeps the frame it had")
    {
        Fixture f;
        const EntityID standing = FaintEffect::spawn(f.registry, *f.assets, f.bird("walker"), f.config);
        REQUIRE(f.registry.has<AnimationComponent>(standing));
        CHECK(f.registry.get<AnimationComponent>(standing)->currentAnimation == "idle");

        const EntityID still = FaintEffect::spawn(f.registry, *f.assets, f.bird("no_such_set"), f.config);
        CHECK_FALSE(f.registry.has<AnimationComponent>(still));
        REQUIRE(f.registry.has<SpriteFrameComponent>(still));
        CHECK(f.registry.get<SpriteFrameComponent>(still)->texturePath == "old.png");
    }

    TEST_CASE("one that isn't drawn, or isn't there, leaves no picture")
    {
        Fixture f;
        const EntityID unseen = f.bird("hopper");
        SUBCASE("no sprite") { f.registry.remove<SpriteAssetComponent>(unseen); }
        SUBCASE("away") { f.registry.remove<PositionComponent>(unseen); }
        CHECK(FaintEffect::spawn(f.registry, *f.assets, unseen, f.config) == engine::NullEntity);
        CHECK(f.registry.collect<FaintComponent>().empty());
    }

    TEST_CASE("it is seen while hurt, then hidden and shown three times, then gone")
    {
        Fixture f;
        CHECK(FaintEffect::seconds(f.config) == doctest::Approx(0.92f));
        const EntityID bird = f.bird("hopper");
        const EntityID picture = FaintEffect::spawn(f.registry, *f.assets, bird, f.config);
        CHECK_FALSE(FaintEffect::isHidden(f.registry, picture));
        CHECK_FALSE(FaintEffect::isHidden(f.registry, bird)); // never, for anybody else

        float now = 0.f;
        const auto hiddenAt = [&](float seconds)
        {
            LifetimeSystem::update(f.registry, seconds - now);
            now = seconds;
            REQUIRE(f.registry.alive(picture));
            return FaintEffect::isHidden(f.registry, picture);
        };
        CHECK_FALSE(hiddenAt(0.19f));
        for (int blink = 0; blink < 3; ++blink)
        {
            CAPTURE(blink);
            const float begin = 0.2f + 0.24f * static_cast<float>(blink);
            CHECK(hiddenAt(begin + 0.01f));
            CHECK(hiddenAt(begin + 0.11f));
            CHECK_FALSE(hiddenAt(begin + 0.13f));
            CHECK_FALSE(hiddenAt(begin + 0.23f));
        }
        LifetimeSystem::update(f.registry, 0.02f);
        CHECK_FALSE(f.registry.alive(picture));
        CHECK(f.registry.alive(bird));
    }
}

} // namespace pokemon_rpg
