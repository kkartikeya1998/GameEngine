// Tests for AnimationSystem (engine/ecs/systems/AnimationSystem.h): normal
// playback and the S03 guard against frame durations <= 0, which used to
// loop forever inside advance().
#include <doctest/doctest.h>

#include <cmath>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>

#include "engine/assets/AssetDatabase.h"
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
            clip.frameRectAt = [](Direction, int frame) { return sf::IntRect{{frame * 16, 0}, {16, 16}}; };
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

    TEST_CASE("a packed-strip clip with frame_duration 0 does not hang")
    {
        auto assets = makeAssets({{"components",
                                   {{"Animation",
                                     {{"hero_walk",
                                       {{"texture", "hero.png"},
                                        {"frame_width", 16},
                                        {"frame_height", 16},
                                        {"columns", 4},
                                        {"frame_duration", 0.0},
                                        {"directions", {{"down", {{"start_index", 0}, {"frame_count", 4}}}}}}}}}}}});
        AnimationSystem system(*assets);
        Registry registry;
        EntityID e = makeAnimated(registry, "hero", "walk");

        system.update(registry, 0.5f);
        CHECK(registry.get<AnimationComponent>(e)->currentFrame == 1);
        CHECK(registry.get<SpriteFrameComponent>(e)->textureRect == sf::IntRect{{16, 0}, {16, 16}});
    }
}
