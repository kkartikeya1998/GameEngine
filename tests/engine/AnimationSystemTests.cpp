// Tests for AnimationSystem (engine/ecs/systems/AnimationSystem.h): normal
// playback and the S03 guard against frame durations <= 0, which used to
// loop forever inside advance(). The guard is exercised through custom
// resolvers: a packed strip with frame_duration <= 0 no longer loads
// (AssetDatabaseTests, S18), and the guard stays for other clip sources (D28).
#include <doctest/doctest.h>

#include <cmath>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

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

namespace
{
    // Serves one in-memory JSON document, so packed-strip clips can be
    // loaded through AssetDatabase without touching the file system.
    class InMemorySource : public IMetadataSource
    {
    public:
        explicit InMemorySource(nlohmann::json doc) : doc_(std::move(doc)) {}
        Result<nlohmann::json, AssetError> load(const std::filesystem::path &) const override
        {
            return Result<nlohmann::json, AssetError>::Ok(doc_);
        }

    private:
        nlohmann::json doc_;
    };

    std::unique_ptr<AssetDatabase> makeAssets(const nlohmann::json &doc = nlohmann::json::object())
    {
        auto assets = std::make_unique<AssetDatabase>(EngineConfig{});
        assets->loadFile("in-memory.json", InMemorySource{doc});
        assets->finalize();
        return assets;
    }

    // A clip from the custom resolver: `frames` frames, every frame lasting
    // `duration` seconds.
    ClipResolver fixedClip(int frames, float duration, bool loop = true)
    {
        return [=](const std::string &, const std::string &) -> std::optional<AnimationClip>
        {
            AnimationClip clip;
            clip.texturePath = "sheet.png";
            clip.frameWidth = 16;
            clip.loop = loop;
            clip.frameCountAt = [frames](Direction) { return frames; };
            clip.frameDurationAt = [duration](int) { return duration; };
            clip.frameRectAt = [](Direction, int frame) { return IntRect{{frame * 16, 0}, {16, 16}}; };
            return clip;
        };
    }

    EntityID makeAnimated(Registry &registry, const std::string &assetId = "hero", const std::string &animation = "walk")
    {
        EntityID id = registry.create();
        registry.add<SpriteAssetComponent>(id, assetId, RenderLayer::Characters);
        registry.add<SpriteFrameComponent>(id);
        registry.add<DirectionComponent>(id, Direction::DOWN);
        registry.add<AnimationComponent>(id, animation);
        return id;
    }
}

TEST_SUITE("AnimationSystem")
{
    TEST_CASE("advances one frame per elapsed duration and loops")
    {
        auto assets = makeAssets();
        AnimationSystem system(*assets, fixedClip(3, 0.1f));
        Registry registry;
        EntityID e = makeAnimated(registry);

        system.update(registry, 0.25f); // two frames elapse, 0.05 s carried
        CHECK(registry.get<AnimationComponent>(e)->currentFrame == 2);
        CHECK(registry.get<SpriteFrameComponent>(e)->textureRect.position.x == 32);

        system.update(registry, 0.1f); // wraps to frame 0
        CHECK(registry.get<AnimationComponent>(e)->currentFrame == 0);
    }

    TEST_CASE("a zero frame duration advances one frame per update instead of hanging")
    {
        auto assets = makeAssets();
        AnimationSystem system(*assets, fixedClip(3, 0.f));
        Registry registry;
        EntityID e = makeAnimated(registry);

        system.update(registry, 0.016f);
        CHECK(registry.get<AnimationComponent>(e)->currentFrame == 1);
        CHECK(registry.get<AnimationComponent>(e)->elapsed == 0.f);
        system.update(registry, 1.f);
        CHECK(registry.get<AnimationComponent>(e)->currentFrame == 2);
        system.update(registry, 1.f);
        CHECK(registry.get<AnimationComponent>(e)->currentFrame == 0);
    }

    TEST_CASE("negative and NaN durations are treated like zero")
    {
        auto assets = makeAssets();
        Registry registry;
        EntityID e = makeAnimated(registry);

        SUBCASE("negative")
        {
            AnimationSystem system(*assets, fixedClip(4, -1.f));
            system.update(registry, 0.5f);
        }
        SUBCASE("NaN")
        {
            AnimationSystem system(*assets, fixedClip(4, std::nanf("")));
            system.update(registry, 0.5f);
        }
        CHECK(registry.get<AnimationComponent>(e)->currentFrame == 1);
    }

    TEST_CASE("a non-looping clip with zero duration finishes on its last frame")
    {
        auto assets = makeAssets();
        AnimationSystem system(*assets, fixedClip(2, 0.f, /*loop=*/false));
        Registry registry;
        EntityID e = makeAnimated(registry);

        system.update(registry, 0.016f);
        system.update(registry, 0.016f);
        const auto &anim = *registry.get<AnimationComponent>(e);
        CHECK(anim.currentFrame == 1);
        CHECK(anim.finished);
        CHECK_FALSE(anim.playing);
    }

    TEST_CASE("a clip reporting zero frames stays on frame 0")
    {
        auto assets = makeAssets();
        AnimationSystem system(*assets, fixedClip(0, 0.1f));
        Registry registry;
        EntityID e = makeAnimated(registry);

        system.update(registry, 0.25f);
        CHECK(registry.get<AnimationComponent>(e)->currentFrame == 0);
    }

    TEST_CASE("an entity without a direction plays the clip facing down")
    {
        auto assets = makeAssets();
        std::vector<Direction> asked;
        AnimationSystem system(*assets, [&asked](const std::string &clipSet, const std::string &animation)
                               {
                                   auto clip = fixedClip(2, 0.1f)(clipSet, animation);
                                   clip->frameRectAt = [&asked](Direction direction, int frame)
                                   {
                                       asked.push_back(direction);
                                       return IntRect{{frame * 16, 0}, {16, 16}};
                                   };
                                   return clip;
                               });
        Registry registry;
        const EntityID e = makeAnimated(registry);
        registry.remove<DirectionComponent>(e);

        system.update(registry, 0.15f);
        CHECK(registry.get<AnimationComponent>(e)->currentFrame == 1);
        CHECK(registry.get<SpriteFrameComponent>(e)->textureRect == IntRect{{16, 0}, {16, 16}});
        CHECK(asked == std::vector<Direction>{Direction::DOWN});
        CHECK_FALSE(registry.has<DirectionComponent>(e));
    }

    TEST_CASE("clips are looked up in the component's clip set, or the sprite's asset id when it is empty")
    {
        auto assets = makeAssets();
        std::string asked;
        AnimationSystem system(*assets, [&asked](const std::string &clipSet, const std::string &animation)
                               {
                                   asked = clipSet + "/" + animation;
                                   return fixedClip(2, 0.1f)(clipSet, animation);
                               });
        Registry registry;
        EntityID e = makeAnimated(registry, "hero", "walk");

        system.update(registry, 0.f);
        CHECK(asked == "hero/walk");

        registry.get<AnimationComponent>(e)->clipSet = "set";
        system.update(registry, 0.f);
        CHECK(asked == "set/walk");
    }

    TEST_CASE("the clips of an AnimationSet are played without asking the custom resolver")
    {
        TempFolder root("animation_system_set");
        root.write("animations/hero.anim.json", R"({"pixelsPerTile": 16, "clips": {
            "walk": {"image": "hero.png", "frame": [16, 24], "layout": "rows8", "durations": [6, 12]}}})");
        AssetDatabase assets(EngineConfig{});
        assets.loadFolder(root.path(), JsonMetadataSource{});
        assets.finalize();
        int asked = 0;
        AnimationSystem system(assets, [&asked](const std::string &clipSet, const std::string &animation)
                               {
                                   ++asked;
                                   return fixedClip(2, 0.1f)(clipSet, animation);
                               });
        Registry registry;
        const EntityID e = makeAnimated(registry, "hero", "walk");
        registry.get<DirectionComponent>(e)->facing = Direction::RIGHT;

        system.update(registry, 0.15f); // frame 0 lasts 0.1 s, frame 1 lasts 0.2 s
        CHECK(registry.get<SpriteFrameComponent>(e)->texturePath == "hero.png");
        CHECK(registry.get<SpriteFrameComponent>(e)->textureRect == IntRect{{16, 48}, {16, 24}});
        system.update(registry, 0.1f);
        CHECK(registry.get<AnimationComponent>(e)->currentFrame == 1);
        system.update(registry, 0.1f);
        CHECK(registry.get<AnimationComponent>(e)->currentFrame == 0);

        // A clip the set doesn't have keeps the frame; the old sources aren't tried.
        registry.get<AnimationComponent>(e)->play("run");
        system.update(registry, 0.1f);
        CHECK(registry.get<SpriteFrameComponent>(e)->texturePath == "hero.png");
        CHECK(asked == 0);
    }
}
