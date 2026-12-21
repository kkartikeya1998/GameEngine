// Tests for CatchEffect (pokemon_rpg/ecs/graphics/CatchEffect.h, wild_pokemon WP09):
// the picture of a caught Pokemon and how it goes into the ball.
#include <doctest/doctest.h>

#include <optional>

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/SpriteFrameComponent.h"
#include "pokemon_rpg/ecs/battle/CreatureComponent.h"
#include "pokemon_rpg/ecs/graphics/CatchEffect.h"
#include "pokemon_rpg/ecs/lifetime/LifetimeComponent.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"

namespace pokemon_rpg
{
using engine::CollisionComponent;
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
    // One that hovers 20 px over (100, 200).
    EntityID bird(Registry &registry)
    {
        const EntityID id = registry.create();
        registry.add<PositionComponent>(id, 100.f, 200.f);
        registry.add<CollisionComponent>(id, 0.f, 0.f, 16.f, 10.f);
        registry.add<ElevationComponent>(id).z = 20.f;
        registry.add<SpriteAssetComponent>(id, "bird", RenderLayer::Characters, 1.5f);
        registry.add<SpriteFrameComponent>(id, "bird", "bird.png", IntRect{{4, 8}, {32, 32}}, 32);
        registry.add<CreatureComponent>(id);
        return id;
    }
}

TEST_SUITE("CatchEffect")
{
    TEST_CASE("the picture keeps the frame, the place and the shadow of who was caught, and is nothing else")
    {
        Registry registry;
        const EntityID caught = bird(registry);
        const EntityID picture = CatchEffect::spawn(registry, caught, {130.f, 150.f}, 0.5f);
        REQUIRE(picture != engine::NullEntity);
        registry.destroy(caught);

        CHECK(registry.get<PositionComponent>(picture)->x == 100.f);
        CHECK(registry.get<ElevationComponent>(picture)->z == 20.f);
        CHECK(registry.get<SpriteAssetComponent>(picture)->renderScale == 1.5f);
        CHECK(registry.get<SpriteFrameComponent>(picture)->textureRect == IntRect{{4, 8}, {32, 32}});
        CHECK(registry.get<CaughtComponent>(picture)->footprint.x == 92.f);
        CHECK(registry.get<CaughtComponent>(picture)->footprint.width == 16.f);
        CHECK(registry.get<LifetimeComponent>(picture)->remainingSeconds == 0.5f);
        CHECK_FALSE(registry.has<CollisionComponent>(picture));
        CHECK_FALSE(registry.has<CreatureComponent>(picture));
    }

    TEST_CASE("it starts slowly in its size and ends as nothing in the ball")
    {
        Registry registry;
        const EntityID picture = CatchEffect::spawn(registry, bird(registry), {130.f, 150.f}, 0.5f);
        const auto poseWith = [&](float left)
        {
            registry.get<LifetimeComponent>(picture)->remainingSeconds = left;
            const std::optional<CatchEffect::Pose> pose = CatchEffect::poseOf(registry, picture);
            REQUIRE(pose.has_value());
            return *pose;
        };
        CHECK(poseWith(0.5f).scale == 1.f);
        CHECK(poseWith(0.5f).shift == Vec2f{0.f, 0.f});
        CHECK(poseWith(0.25f).scale == doctest::Approx(0.75f));
        CHECK(poseWith(0.25f).shift.x == doctest::Approx(7.5f)); // from its feet, drawn at (100, 180)
        CHECK(poseWith(0.25f).shift.y == doctest::Approx(-7.5f));
        CHECK(poseWith(0.f).scale == 0.f);
        CHECK(poseWith(0.f).shift == Vec2f{30.f, -30.f});
    }

    TEST_CASE("there is no picture without any time or of one that isn't drawn, and no pose for others")
    {
        Registry registry;
        const EntityID one = bird(registry);
        CHECK(CatchEffect::spawn(registry, one, {}, 0.f) == engine::NullEntity);
        CHECK_FALSE(CatchEffect::poseOf(registry, one).has_value());
        registry.remove<SpriteFrameComponent>(one);
        CHECK(CatchEffect::spawn(registry, one, {}, 0.5f) == engine::NullEntity);
    }
}

} // namespace pokemon_rpg
