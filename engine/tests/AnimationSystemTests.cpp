// Tests for AnimationSystem (engine/ecs/systems/AnimationSystem.h). It has no
// guard against clips without frames or with durations <= 0: AnimationSet
// rejects them when it is loaded (AnimationSetTests).
#include <doctest/doctest.h>

#include <string>

#include "TempFolder.h"
#include "engine/assets/AssetDatabase.h"
#include "engine/assets/source/JsonMetadataSource.h"
#include "engine/core/EngineConfig.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/AnimationComponent.h"
#include "engine/ecs/components/DirectionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/SpriteFrameComponent.h"
#include "engine/ecs/systems/AnimationSystem.h"

namespace engine
{
namespace
{
    // The sets "hero" and "other", whose clips have frames of 16x24 pixels and
    // one row per direction. Durations are in ticks of 1/60 s.
    struct Fixture
    {
        explicit Fixture(const std::string &name) : root("animation_system_" + name), assets(EngineConfig{})
        {
            root.write("animations/hero.anim.json", R"({"pixelsPerTile": 16, "clips": {
                "walk": {"image": "hero.png", "frame": [16, 24], "layout": "rows8", "durations": [6, 6, 6]},
                "uneven": {"image": "hero.png", "frame": [16, 24], "layout": "rows8", "durations": [6, 12]},
                "faint": {"image": "hero.png", "frame": [16, 24], "layout": "rows8", "durations": [6, 6],
                          "loop": false},
                "lunge": {"image": "hero.png", "frame": [16, 24], "layout": "rows8", "durations": [6, 6],
                          "offset": [1, 10], "frameOffsets": [[0, 0], [2, -4]]}}})");
            root.write("animations/other.anim.json", R"({"pixelsPerTile": 16, "clips": {
                "walk": {"image": "other.png", "frame": [16, 24], "layout": "rows8", "durations": [6]}}})");
            assets.loadFolder(root.path(), JsonMetadataSource{});
            assets.finalize();
        }

        EntityID makeAnimated(const std::string &animation)
        {
            const EntityID id = registry.create();
            registry.add<SpriteAssetComponent>(id, "hero", RenderLayer::Characters);
            registry.add<SpriteFrameComponent>(id);
            registry.add<DirectionComponent>(id, Direction::DOWN);
            registry.add<AnimationComponent>(id, animation);
            return id;
        }

        const AnimationComponent &animation(EntityID id) { return *registry.get<AnimationComponent>(id); }
        const SpriteFrameComponent &frame(EntityID id) { return *registry.get<SpriteFrameComponent>(id); }

        TempFolder root;
        AssetDatabase assets;
        Registry registry;
        AnimationSystem system{assets};
    };
}

TEST_SUITE("AnimationSystem")
{
    TEST_CASE("advances one frame per elapsed duration and loops")
    {
        Fixture f("loop");
        const EntityID e = f.makeAnimated("walk");

        f.system.update(f.registry, 0.25f); // two frames elapse, 0.05 s carried
        CHECK(f.animation(e).currentFrame == 2);
        CHECK(f.frame(e).textureRect == IntRect{{32, 0}, {16, 24}});

        f.system.update(f.registry, 0.1f); // wraps to frame 0
        CHECK(f.animation(e).currentFrame == 0);
    }

    TEST_CASE("each frame lasts its own duration")
    {
        Fixture f("uneven");
        const EntityID e = f.makeAnimated("uneven");
        f.system.update(f.registry, 0.15f); // frame 0 lasts 0.1 s, frame 1 lasts 0.2 s
        CHECK(f.animation(e).currentFrame == 1);
        f.system.update(f.registry, 0.1f);
        CHECK(f.animation(e).currentFrame == 1);
        f.system.update(f.registry, 0.1f);
        CHECK(f.animation(e).currentFrame == 0);
    }

    TEST_CASE("a non-looping clip finishes on its last frame")
    {
        Fixture f("finish");
        const EntityID e = f.makeAnimated("faint");
        f.system.update(f.registry, 1.f);
        CHECK(f.animation(e).currentFrame == 1);
        CHECK(f.animation(e).finished);
        CHECK_FALSE(f.animation(e).playing);
        f.system.update(f.registry, 1.f);
        CHECK(f.animation(e).currentFrame == 1);
    }

    TEST_CASE("the direction chooses the strip, and an entity without one faces down")
    {
        Fixture f("direction");
        const EntityID e = f.makeAnimated("walk");
        f.registry.get<DirectionComponent>(e)->facing = Direction::RIGHT;
        f.system.update(f.registry, 0.15f);
        CHECK(f.frame(e).textureRect == IntRect{{16, 48}, {16, 24}});

        f.registry.remove<DirectionComponent>(e);
        f.system.update(f.registry, 0.f);
        CHECK(f.frame(e).textureRect == IntRect{{16, 0}, {16, 24}});
        CHECK_FALSE(f.registry.has<DirectionComponent>(e));
    }

    TEST_CASE("clips are looked up in the component's clip set, or the sprite's asset id when it is empty")
    {
        Fixture f("lookup");
        const EntityID e = f.makeAnimated("walk");
        f.system.update(f.registry, 0.f);
        CHECK(f.frame(e).texturePath == "hero.png");

        f.registry.get<AnimationComponent>(e)->clipSet = "other";
        f.system.update(f.registry, 0.f);
        CHECK(f.frame(e).texturePath == "other.png");
    }

    TEST_CASE("the frame's offset is the clip's plus the current frame's, and 0 for a clip without one")
    {
        Fixture f("offset");
        const EntityID e = f.makeAnimated("lunge");
        f.system.update(f.registry, 0.f);
        CHECK(f.frame(e).offset == Vec2f{1.f, 10.f});

        f.system.update(f.registry, 0.15f); // frame 1
        REQUIRE(f.animation(e).currentFrame == 1);
        CHECK(f.frame(e).offset == Vec2f{3.f, 6.f});

        f.registry.get<DirectionComponent>(e)->facing = Direction::UP; // the same in every direction
        f.system.update(f.registry, 0.f);
        CHECK(f.frame(e).offset == Vec2f{3.f, 6.f});

        f.registry.get<AnimationComponent>(e)->play("walk");
        f.system.update(f.registry, 0.f);
        CHECK(f.frame(e).offset == Vec2f{});
    }

    TEST_CASE("a driven clip shows the frame of its progress and isn't advanced by time")
    {
        Fixture f("driven");
        const EntityID e = f.makeAnimated("walk");
        auto &animation = *f.registry.get<AnimationComponent>(e);

        animation.drive("uneven", 0.f); // frames of 0.1 s and 0.2 s: shares [0, 1/3), [1/3, 1]
        CHECK_FALSE(animation.playing);
        f.system.update(f.registry, 0.f);
        CHECK(f.animation(e).currentFrame == 0);
        f.system.update(f.registry, 5.f); // time doesn't move it
        CHECK(f.animation(e).currentFrame == 0);
        CHECK_FALSE(f.animation(e).finished);

        f.registry.get<AnimationComponent>(e)->drive("uneven", 0.3f);
        f.system.update(f.registry, 0.f);
        CHECK(f.animation(e).currentFrame == 0);
        f.registry.get<AnimationComponent>(e)->drive("uneven", 0.34f); // past the boundary
        f.system.update(f.registry, 0.f);
        CHECK(f.animation(e).currentFrame == 1);
        CHECK(f.frame(e).textureRect == IntRect{{16, 0}, {16, 24}});
        f.registry.get<AnimationComponent>(e)->drive("uneven", 1.f); // the end: the last frame
        f.system.update(f.registry, 0.f);
        CHECK(f.animation(e).currentFrame == 1);

        f.registry.get<AnimationComponent>(e)->drive("uneven", 7.f); // clamped
        CHECK(f.animation(e).progress == 1.f);
        f.registry.get<AnimationComponent>(e)->drive("uneven", -1.f);
        CHECK(f.animation(e).progress == 0.f);
    }

    TEST_CASE("a driven frame gets its offset, like a played one")
    {
        Fixture f("driven_offset");
        const EntityID e = f.makeAnimated("walk");
        f.registry.get<AnimationComponent>(e)->drive("lunge", 0.75f); // frame 1
        f.system.update(f.registry, 0.f);
        CHECK(f.frame(e).offset == Vec2f{3.f, 6.f});
    }

    TEST_CASE("play after drive hands the clip back to the clock, from its first frame")
    {
        Fixture f("drive_then_play");
        const EntityID e = f.makeAnimated("walk");
        f.registry.get<AnimationComponent>(e)->drive("walk", 0.9f); // frame 2 of 3
        f.system.update(f.registry, 0.f);
        REQUIRE(f.animation(e).currentFrame == 2);

        f.registry.get<AnimationComponent>(e)->play("walk"); // the same clip: restarted, not kept
        CHECK(f.animation(e).playing);
        CHECK_FALSE(f.animation(e).driven);
        f.system.update(f.registry, 0.f);
        CHECK(f.animation(e).currentFrame == 0);
        f.system.update(f.registry, 0.15f); // the clock again
        CHECK(f.animation(e).currentFrame == 1);

        f.registry.get<AnimationComponent>(e)->play("walk"); // playing: kept
        CHECK(f.animation(e).currentFrame == 1);
    }

    TEST_CASE("drive keeps the frame of the same clip and starts another one at 0")
    {
        Fixture f("drive_frames");
        const EntityID e = f.makeAnimated("walk");
        f.system.update(f.registry, 0.15f);
        REQUIRE(f.animation(e).currentFrame == 1);
        f.registry.get<AnimationComponent>(e)->drive("walk", 0.f);
        CHECK(f.animation(e).currentFrame == 1); // until the next update
        f.registry.get<AnimationComponent>(e)->drive("uneven", 0.f);
        CHECK(f.animation(e).currentFrame == 0);
    }

    TEST_CASE("clipOf finds a clip of the entity's set as update does, and logs nothing for a missing one")
    {
        Fixture f("clip_of");
        const EntityID e = f.makeAnimated("walk");
        const AnimationSet::Clip *walk = f.system.clipOf(f.registry, e, "walk");
        REQUIRE(walk != nullptr);
        CHECK(walk->frameCount() == 3);
        CHECK(f.system.clipOf(f.registry, e, "lunge") != nullptr);
        CHECK(f.system.clipOf(f.registry, e, "jump") == nullptr);

        f.registry.get<AnimationComponent>(e)->clipSet = "other";
        REQUIRE(f.system.clipOf(f.registry, e, "walk") != nullptr);
        CHECK(f.system.clipOf(f.registry, e, "walk")->frameCount() == 1);
        CHECK(f.system.clipOf(f.registry, e, "lunge") == nullptr);

        f.registry.remove<SpriteAssetComponent>(e);
        CHECK(f.system.clipOf(f.registry, e, "walk") == nullptr);
        const EntityID bare = f.registry.create();
        CHECK(f.system.clipOf(f.registry, bare, "walk") == nullptr);
    }

    TEST_CASE("an unknown clip or set keeps the frame")
    {
        Fixture f("missing");
        const EntityID e = f.makeAnimated("walk");
        f.system.update(f.registry, 0.15f);
        const IntRect before = f.frame(e).textureRect;

        f.registry.get<AnimationComponent>(e)->play("run");
        f.system.update(f.registry, 0.1f);
        CHECK(f.frame(e).textureRect == before);

        f.registry.get<AnimationComponent>(e)->clipSet = "nobody";
        f.system.update(f.registry, 0.1f);
        CHECK(f.frame(e).textureRect == before);
        CHECK(f.frame(e).texturePath == "hero.png");
    }
}

} // namespace engine
