// Tests for PmdClipResolver (game/ecs/animation/PmdClipResolver.h). S03 guard:
// a frameDurations array shorter than frameCount used to be read out of bounds.
// Validation rejects such a clip at load (S18); the guard stays for metadata
// that skips validation (D28), so those tests load broken/pmd.json unvalidated.
#include <doctest/doctest.h>

#include "TestAssets.h"
#include "TestUnvalidatedAssets.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/AnimationComponent.h"
#include "engine/ecs/components/DirectionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/SpriteFrameComponent.h"
#include "engine/ecs/systems/AnimationSystem.h"
#include "game/ecs/animation/PmdClipResolver.h"

TEST_SUITE("PmdClipResolver")
{
    TEST_CASE("resolves a clip from the PMD set and converts durations from ticks to seconds")
    {
        auto assets = TestAssets::makePmdAssets();
        ClipResolver resolve = PmdClipResolver::make(*assets);

        auto clip = resolve("walker", "Walk");
        REQUIRE(clip.has_value());
        CHECK(clip->texturePath == "creature-walk.png");
        CHECK(clip->frameCountAt(Direction::DOWN) == 4);
        CHECK(clip->frameDurationAt(1) == doctest::Approx(0.1f)); // 6 ticks at 60 Hz
        CHECK(clip->frameRectAt(Direction::DOWN, 2).position.x == 64);
    }

    TEST_CASE("unknown set or clip resolves to nullopt")
    {
        auto assets = TestAssets::makePmdAssets();
        ClipResolver resolve = PmdClipResolver::make(*assets);
        CHECK_FALSE(resolve("missing", "Walk").has_value());
        CHECK_FALSE(resolve("walker", "Attack").has_value());
    }

    TEST_CASE("a frame past the end of frameDurations reads as duration 0")
    {
        auto assets = TestAssets::makeUnvalidatedAssets({"broken/pmd.json"});
        auto clip = PmdClipResolver::make(*assets)("shortDurations", "Walk");
        REQUIRE(clip.has_value());
        CHECK(clip->frameDurationAt(2) == 0.f);
        CHECK(clip->frameDurationAt(3) == 0.f);
        CHECK(clip->frameDurationAt(-1) == 0.f);
    }

    TEST_CASE("AnimationSystem plays a short durations array without hanging")
    {
        auto assets = TestAssets::makeUnvalidatedAssets({"broken/pmd.json"});
        AnimationSystem system(*assets, PmdClipResolver::make(*assets));
        Registry registry;
        EntityID e = registry.create();
        registry.add<SpriteAssetComponent>(e, "shortDurations", RenderLayer::Characters);
        registry.add<SpriteFrameComponent>(e);
        registry.add<DirectionComponent>(e, Direction::DOWN);
        registry.add<AnimationComponent>(e, "Walk");

        system.update(registry, 0.25f); // frames 0 and 1 last 0.1 s each, frame 2 has none
        CHECK(registry.get<AnimationComponent>(e)->currentFrame == 3);
        system.update(registry, 0.016f); // frame 3 has none either: one frame per update, loops
        CHECK(registry.get<AnimationComponent>(e)->currentFrame == 0);
    }
}
