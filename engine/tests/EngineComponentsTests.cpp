// Tests for the engine's prefab components (engine/ecs/EngineComponents.h):
// "sprite", "animation" and "collider", parsed, checked and spawned through a registry.
#include <doctest/doctest.h>

#include <limits>
#include <string>
#include <vector>

#include "TempFolder.h"
#include "engine/assets/AssetDatabase.h"
#include "engine/assets/source/JsonMetadataSource.h"
#include "engine/core/EngineConfig.h"
#include "engine/ecs/EngineComponents.h"
#include "engine/ecs/components/AnimationComponent.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/SpriteFrameComponent.h"

namespace engine
{
namespace
{
    using Errors = std::vector<std::string>;
    using nlohmann::json;

    // A world of 128 px tiles and the sheet "props" (256 px per tile, so half
    // size) with the frame "tree". The animation set "hero" (64 px per tile, so
    // double size) has the clips "idle" (with offsets) and "run", its copy.
    struct Fixture
    {
        explicit Fixture(const std::string &name) : assets(config())
        {
            TempFolder root("engine_components_" + name);
            root.write("sheets/props.sheet.json",
                       R"({"image": "props.png", "pixelsPerTile": 256, "frames": {"tree": [1, 2, 30, 40]}})");
            root.write("animations/hero.anim.json", R"({"pixelsPerTile": 64, "clips": {
                "idle": {"image": "idle.png", "frame": [8, 9], "layout": "rows8", "durations": [6, 6],
                         "offset": [1, 2], "frameOffsets": [[3, 4], [5, 6]]},
                "run": {"copy": "idle", "speed": 2}}})");
            assets.loadFolder(root.path(), JsonMetadataSource{});
            assets.finalize();
            registerEngineComponents(components);
        }

        static EngineConfig config()
        {
            EngineConfig config; // no asset root: images aren't checked
            config.tileSize = 128;
            return config;
        }

        EntityID spawn(const char *text)
        {
            const auto defs = components.parse(json::parse(text), "components", assets);
            const std::string first = defs.ok() ? "" : defs.error().front();
            REQUIRE_MESSAGE(defs.ok(), first);
            const EntityID entity = registry.create();
            components.spawn(defs.value(), registry, entity, assets);
            return entity;
        }

        Errors errors(const char *text) const
        {
            const auto defs = components.parse(json::parse(text), "components", assets);
            return defs.ok() ? Errors{} : defs.error();
        }

        AssetDatabase assets;
        ComponentRegistry components;
        Registry registry;
    };
}

TEST_SUITE("EngineComponents")
{
    TEST_CASE("sprite takes its image, rectangle and scale from the sheet")
    {
        Fixture f("sprite");
        const EntityID e = f.spawn(R"({"sprite": {"sheet": "props", "frame": "tree"}})");

        const auto *asset = f.registry.get<SpriteAssetComponent>(e);
        REQUIRE(asset != nullptr);
        CHECK(asset->renderScale == 0.5f);
        CHECK(asset->layer == RenderLayer::Characters);
        CHECK(asset->sortOffset == 0.f);
        const auto *frame = f.registry.get<SpriteFrameComponent>(e);
        REQUIRE(frame != nullptr);
        CHECK(frame->name == "tree");
        CHECK(frame->texturePath == "props.png");
        CHECK(frame->textureRect == IntRect{{1, 2}, {30, 40}});
        CHECK(frame->sourceTileSize == 256);
        CHECK_FALSE(f.registry.has<CollisionComponent>(e));
    }

    TEST_CASE("scale multiplies the sheet's scale, for the sprite, its sort offset and its collider")
    {
        Fixture f("scale");
        const EntityID e = f.spawn(R"({
            "sprite": {"sheet": "props", "frame": "tree", "scale": 4, "layer": "groundDecoration", "sortOffset": -10},
            "collider": {"offset": [1, -2], "size": [3, 4], "solid": false}
        })");
        const auto *asset = f.registry.get<SpriteAssetComponent>(e);
        CHECK(asset->renderScale == 2.f);
        CHECK(asset->layer == RenderLayer::GroundDecoration);
        CHECK(asset->sortOffset == -20.f);
        const auto *box = f.registry.get<CollisionComponent>(e);
        REQUIRE(box != nullptr);
        CHECK(box->offsetX == 2.f);
        CHECK(box->offsetY == -4.f);
        CHECK(box->width == 6.f);
        CHECK(box->height == 8.f);
        CHECK_FALSE(box->solid);
        CHECK(box->offsetZ == 0.f);
        CHECK(box->sizeZ == std::numeric_limits<float>::infinity()); // no height: unbounded upwards
    }

    TEST_CASE("a collider's third offset and size are its vertical extent, scaled like the others")
    {
        Fixture f("collider_height");
        const EntityID e = f.spawn(R"({
            "sprite": {"sheet": "props", "frame": "tree", "scale": 4},
            "collider": {"offset": [1, -2, 3], "size": [3, 4, 5]}
        })");
        const auto *box = f.registry.get<CollisionComponent>(e);
        REQUIRE(box != nullptr);
        CHECK(box->offsetX == 2.f);
        CHECK(box->offsetY == -4.f);
        CHECK(box->offsetZ == 6.f);
        CHECK(box->width == 6.f);
        CHECK(box->height == 8.f);
        CHECK(box->sizeZ == 10.f);

        const EntityID tiles = f.spawn(R"({"collider": {"size": [1, 0.5, 0.25], "unit": "tiles"}})");
        CHECK(f.registry.get<CollisionComponent>(tiles)->sizeZ == 32.f);
        CHECK(f.registry.get<CollisionComponent>(tiles)->offsetZ == 0.f);
    }

    TEST_CASE("a collider in tiles needs no sprite and is solid by default")
    {
        Fixture f("tiles");
        const EntityID e = f.spawn(R"({"collider": {"size": [1, 0.5], "unit": "tiles"}})");
        const auto *box = f.registry.get<CollisionComponent>(e);
        REQUIRE(box != nullptr);
        CHECK(box->width == 128.f);
        CHECK(box->height == 64.f);
        CHECK(box->solid);
        CHECK_FALSE(f.registry.has<SpriteAssetComponent>(e));
    }

    TEST_CASE("a collider's offset and size have two or three numbers, and a given height is above 0")
    {
        Fixture f("collider_height_errors");
        CHECK(f.errors(R"({"collider": {"size": [1, 1, 0], "unit": "tiles"}})") ==
              Errors{"components.collider.size: height must be > 0; leave it out for a box with no top"});
        CHECK(f.errors(R"({"collider": {"size": [1, 1, 1, 1], "unit": "tiles"}})").front() ==
              "components.collider.size: expected 2 or 3 numbers, got an array of 4");
        CHECK(f.errors(R"({"collider": {"offset": [1], "size": [1, 1], "unit": "tiles"}})") ==
              Errors{"components.collider.offset: expected 2 or 3 numbers, got an array of 1"});
    }

    TEST_CASE("a sprite's sheet and frame must exist and its values make sense")
    {
        Fixture f("sprite_errors");
        CHECK(f.errors(R"({"sprite": {"sheet": "prop", "frame": "tree", "scale": 0}})") ==
              Errors{"components.sprite.scale: must be > 0", "components.sprite.sheet: unknown Sheet 'prop'"});
        CHECK(f.errors(R"({"sprite": {"sheet": "props", "frame": "oak"}})") ==
              Errors{"components.sprite.frame: sheet 'props' has no frame 'oak'"});
        CHECK(f.errors(R"({"sprite": {"sheet": "props", "frame": "tree", "layer": "ui"}})").size() == 1);
    }

    TEST_CASE("a collider needs a size, and a sprite when it is in pixels")
    {
        Fixture f("collider_errors");
        CHECK(f.errors(R"({"collider": {"size": [0, 5]}})") ==
              Errors{"components.collider.size: width and depth must be > 0",
                     "components.collider: a size in pixels needs a sprite; use \"unit\": \"tiles\" without one"});
        // A sprite that is there but broken is reported once, not as missing too.
        CHECK(f.errors(R"({"collider": {"size": [5, 5]}, "sprite": {"sheet": "props"}})") ==
              Errors{"components.sprite.frame: required key is missing"});
    }

    TEST_CASE("an animation supplies the sprite's image, and its scale to the sort offset and the collider")
    {
        Fixture f("animation");
        const EntityID e = f.spawn(R"({
            "sprite": {"sortOffset": -10, "scale": 0.5},
            "animation": {"set": "hero", "initial": "run"},
            "collider": {"offset": [0, -20], "size": [16, 12]}
        })");
        const auto *asset = f.registry.get<SpriteAssetComponent>(e);
        REQUIRE(asset != nullptr);
        CHECK(asset->renderScale == 1.f); // 128 / 64, halved by the sprite
        CHECK(asset->sortOffset == -10.f);
        const auto *frame = f.registry.get<SpriteFrameComponent>(e);
        REQUIRE(frame != nullptr); // drawn right away, not only after the first update
        CHECK(frame->texturePath == "idle.png");
        CHECK(frame->textureRect == IntRect{{0, 0}, {8, 9}});
        CHECK(frame->offset == Vec2f{4.f, 6.f}); // the first frame's, in image px: the copy keeps them
        const auto *animation = f.registry.get<AnimationComponent>(e);
        REQUIRE(animation != nullptr);
        CHECK(animation->clipSet == "hero");
        CHECK(animation->currentAnimation == "run");
        const auto *box = f.registry.get<CollisionComponent>(e);
        REQUIRE(box != nullptr);
        CHECK(box->offsetY == -20.f);
        CHECK(box->width == 16.f);
    }

    TEST_CASE("an animation wins over a sheet, for the image and every scale")
    {
        Fixture f("animation_and_sheet");
        const EntityID e = f.spawn(R"({
            "sprite": {"sheet": "props", "frame": "tree", "sortOffset": 1},
            "animation": {"set": "hero", "initial": "idle"},
            "collider": {"size": [5, 5]}
        })");
        CHECK(f.registry.get<SpriteAssetComponent>(e)->renderScale == 2.f);
        CHECK(f.registry.get<SpriteAssetComponent>(e)->sortOffset == 2.f);
        CHECK(f.registry.get<SpriteFrameComponent>(e)->texturePath == "idle.png");
        CHECK(f.registry.get<CollisionComponent>(e)->width == 10.f);
    }

    TEST_CASE("a sprite needs a sheet and a frame, or an animation")
    {
        Fixture f("sprite_source");
        CHECK(f.errors(R"({"sprite": {}})") ==
              Errors{"components.sprite: needs \"sheet\" and \"frame\", or an \"animation\" component"});
        CHECK(f.errors(R"({"sprite": {"frame": "tree"}, "animation": {"set": "hero", "initial": "idle"}})") ==
              Errors{"components.sprite.sheet: required key is missing"});
        CHECK(f.components.templateErrors(json::parse(R"({"sprite": {}})"), "components", f.assets).empty());
    }

    TEST_CASE("an animation's set and initial clip must exist, and it needs a sprite")
    {
        Fixture f("animation_errors");
        CHECK(f.errors(R"({"sprite": {}, "animation": {"set": "hreo", "initial": "idle"}})") ==
              Errors{"components.animation.set: unknown AnimationSet 'hreo'"});
        CHECK(f.errors(R"({"sprite": {}, "animation": {"set": "hero", "initial": "walk"}})") ==
              Errors{"components.animation.initial: animation set 'hero' has no clip 'walk'"});
        CHECK(f.errors(R"({"animation": {"set": "hero", "initial": "idle"}})") ==
              Errors{"components.animation: needs a \"sprite\" to draw with; {} is enough"});
        CHECK(f.components
                  .templateErrors(json::parse(R"({"animation": {"set": "hero", "initial": "idle"}})"), "components",
                                  f.assets)
                  .empty());
    }

    TEST_CASE("a template's collider may get its sprite later")
    {
        Fixture f("template");
        CHECK(f.components.templateErrors(json::parse(R"({"collider": {"size": [5, 5]}})"), "components", f.assets)
                  .empty());
    }
}

} // namespace engine
