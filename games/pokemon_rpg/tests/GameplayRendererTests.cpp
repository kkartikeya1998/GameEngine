// Tests for GameplayRenderer (pokemon_rpg/state/GameplayRenderer.h, R12): the
// order in which one gameplay frame reaches the backend, on the session of
// FrameFixture.h. The clip offsets use the set "hero" of fixtures/clip_offsets/;
// the shadow is the frame "shadow" (20 x 8 px) of the fixture's sheet "fx". What
// a battle adds to the frame: BattleHudRendererTests.
#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "FrameFixture.h"
#include "TestAssets.h"
#include "engine/ecs/components/AnimationComponent.h"
#include "engine/ecs/components/CameraComponent.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/SpriteFrameComponent.h"
#include "engine/ecs/systems/AnimationSystem.h"
#include "engine/physics/SpatialIndex.h"
#include "engine/physics/Volume.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/ecs/actor/ActionComponent.h"
#include "pokemon_rpg/ecs/actor/ActorAction.h"
#include "pokemon_rpg/ecs/battle/ProjectileComponent.h"
#include "pokemon_rpg/ecs/graphics/CatchEffect.h"
#include "pokemon_rpg/ecs/graphics/EffectPoseComponent.h"
#include "pokemon_rpg/ecs/graphics/FaintEffect.h"
#include "pokemon_rpg/ecs/graphics/SpriteFlashComponent.h"
#include "pokemon_rpg/ecs/graphics/SpriteDepth.h"
#include "pokemon_rpg/ecs/graphics/TextPlacement.h"
#include "pokemon_rpg/ecs/graphics/TextRenderComponent.h"
#include "pokemon_rpg/ecs/capture/ThrownBallComponent.h"
#include "pokemon_rpg/ecs/interaction/DropBounce.h"
#include "pokemon_rpg/ecs/lifetime/LifetimeComponent.h"
#include "pokemon_rpg/ecs/lifetime/LifetimeSystem.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"
#include "pokemon_rpg/ecs/presence/Presence.h"
#include "pokemon_rpg/session/GameSession.h"
#include "pokemon_rpg/session/SessionNavigation.h"

namespace pokemon_rpg
{
using engine::AnimationComponent;
using engine::AnimationSystem;
using engine::CameraView;
using engine::CollisionComponent;
using engine::EntityID;
using engine::FloatRect;
using engine::FontHandle;
using engine::IntRect;
using engine::PositionComponent;
using engine::Registry;
using engine::RenderLayer;
using engine::SpatialIndex;
using engine::SpriteAssetComponent;
using engine::SpriteDraw;
using engine::SpriteFrameComponent;
using engine::Vec2f;
using engine::kUnbounded;

namespace
{
    struct Fixture : FrameFixture
    {
        // A box in front of the player (its depth 10 px more), a 30 x 10 frame;
        // `sizeZ` its collider's height (a 20 x 10 px footprint). Returns its depth.
        float addBox(float sizeZ = kUnbounded)
        {
            Registry &registry = session->world().registry();
            const PositionComponent at = playerPosition();
            const EntityID box = registry.create();
            registry.add<PositionComponent>(box, at.x, at.y + 10.f);
            registry.add<SpriteAssetComponent>(box, "box", RenderLayer::Characters);
            registry.add<SpriteFrameComponent>(box, "box", "box.png", IntRect{{0, 0}, {30, 10}}, 16);
            registry.add<CollisionComponent>(box, 0.f, 0.f, 20.f, 10.f).sizeZ = sizeZ;
            return spriteDepth(*registry.get<SpriteAssetComponent>(box), *registry.get<PositionComponent>(box));
        }

        // The sprites of a frame drawn now, in the order drawn, named by their
        // frame's width: "player" (16), "box" (30), "shadow" (20).
        std::vector<std::string> drawnOrder()
        {
            drawWorld(FontHandle{});
            std::vector<std::string> names;
            for (const SpriteDraw &sprite : frame.sprites)
                names.push_back(sprite.textureRect.size.x == 16   ? "player"
                                : sprite.textureRect.size.x == 30 ? "box"
                                : sprite.textureRect.size.x == 20 ? "shadow"
                                                                  : "?");
            return names;
        }

        // The shadow's draw in the frame drawn last.
        const SpriteDraw &shadow() const
        {
            for (const SpriteDraw &sprite : frame.sprites)
                if (sprite.textureRect.size.x == 20)
                    return sprite;
            FAIL("no shadow drawn");
            return frame.sprites.front();
        }

        // Where the player's sprite was drawn in a frame drawn now.
        Vec2f drawnPlayer()
        {
            drawWorld(FontHandle{});
            REQUIRE(frame.spritePositions.size() == 1);
            return frame.spritePositions.front();
        }
    };

    bool sameView(const CameraView &a, const CameraView &b)
    {
        return a.centerX == b.centerX && a.centerY == b.centerY && a.viewWidth == b.viewWidth &&
               a.viewHeight == b.viewHeight;
    }
}

TEST_SUITE("GameplayRenderer")
{
    TEST_CASE("a frame draws tiles, sprites, text, then the HUD, nothing of a battle, and returns the camera view")
    {
        Fixture fixture;
        const CameraView view = fixture.drawWorld(FontHandle{1}); // valid; the recorder never looks the font up

        CHECK(sameView(view, fixture.camera));
        CHECK(sameView(fixture.frame.worldView, fixture.camera));
#ifdef ENGINE_DEBUG
        // The player's collider box: the debug pass, after the world.
        const std::vector<std::string> expected{"tile", "sprite", "text", "debug", "screen", "hud",
                                                "hud text"};
#else
        const std::vector<std::string> expected{"tile", "sprite", "text", "screen", "hud",
                                                "hud text"};
#endif
        CHECK(fixture.frame.calls == expected);
        CHECK(fixture.frame.spriteFlash == std::vector<float>{0.5f});
    }

    TEST_CASE("a shake moves the view, not the session's, and not past the map's edge (D191)")
    {
        Fixture fixture; // a map of 1280 x 768 px and a view of 1024 x 576
        const CameraView still = fixture.camera;
        const CameraView moved = fixture.drawWorld(FontHandle{}, Vec2f{6.f, -4.f});
        CHECK(sameView(moved, CameraView{still.centerX + 6.f, still.centerY - 4.f, 1024.f, 576.f}));
        CHECK(sameView(fixture.frame.worldView, moved));
        CHECK(sameView(fixture.session->cameraView().value(), still));
        CHECK(sameView(fixture.drawWorld(FontHandle{}), still));

        Registry &registry = fixture.session->world().registry();
        auto &camera = *registry.get<engine::CameraComponent>(fixture.session->camera());
        camera.centerX = 512.f; // in the top left corner
        camera.centerY = 288.f;
        CHECK(sameView(fixture.drawWorld(FontHandle{}, Vec2f{-6.f, -4.f}), CameraView{512.f, 288.f, 1024.f, 576.f}));
        CHECK(sameView(fixture.drawWorld(FontHandle{}, Vec2f{6.f, 4.f}), CameraView{518.f, 292.f, 1024.f, 576.f}));
        camera.centerX = 1280.f - 512.f; // in the bottom right one
        camera.centerY = 768.f - 288.f;
        CHECK(sameView(fixture.drawWorld(FontHandle{}, Vec2f{6.f, 4.f}), CameraView{768.f, 480.f, 1024.f, 576.f}));
        camera.centerX = 640.f; // a view wider than the map stays in its middle
        camera.viewWidth = 2000.f;
        CHECK(sameView(fixture.drawWorld(FontHandle{}, Vec2f{6.f, 0.f}), CameraView{640.f, 480.f, 2000.f, 576.f}));
    }

    TEST_CASE("a sprite is drawn at its position plus its frame's offset times its scale")
    {
        Fixture fixture;
        Registry &registry = fixture.session->world().registry();
        const EntityID player = fixture.session->player();
        const PositionComponent position = fixture.playerPosition();
        CHECK(fixture.drawnPlayer() == Vec2f{position.x, position.y}); // a sheet's frame: no offset

        registry.get<SpriteAssetComponent>(player)->renderScale = 2.f;
        registry.get<SpriteFrameComponent>(player)->offset = Vec2f{3.f, -5.f}; // image px
        CHECK(fixture.drawnPlayer() == Vec2f{position.x + 6.f, position.y - 10.f});
    }

    TEST_CASE("a set with offsets draws each clip, and each frame, where its offsets put it")
    {
        Fixture fixture;
        const std::unique_ptr<engine::AssetDatabase> clips = TestAssets::makeAssets({"clip_offsets"});
        AnimationSystem animation(*clips);
        Registry &registry = fixture.session->world().registry();
        const EntityID player = fixture.session->player();
        registry.get<SpriteAssetComponent>(player)->renderScale = 2.f;
        AnimationComponent &clip = registry.add<AnimationComponent>(player, "attack");
        clip.clipSet = "hero";
        const PositionComponent position = fixture.playerPosition();

        animation.update(registry, 0.f); // frame 0: the clip's offset, [0, 21]
        CHECK(fixture.drawnPlayer() == Vec2f{position.x, position.y + 42.f});

        animation.update(registry, 0.15f); // frame 1: plus [2, -3]
        CHECK(fixture.drawnPlayer() == Vec2f{position.x + 4.f, position.y + 36.f});

        registry.get<AnimationComponent>(player)->play("lunge"); // a copy: the same offsets
        animation.update(registry, 0.f);
        CHECK(fixture.drawnPlayer() == Vec2f{position.x, position.y + 42.f});

        registry.get<AnimationComponent>(player)->play("idle"); // none
        animation.update(registry, 0.f);
        CHECK(fixture.drawnPlayer() == Vec2f{position.x, position.y});
    }

    TEST_CASE("without a valid font no text is drawn, neither the entities' nor the HUD's")
    {
        Fixture fixture;
        fixture.drawWorld(FontHandle{});

#ifdef ENGINE_DEBUG
        const std::vector<std::string> expected{"tile", "sprite", "debug", "screen", "hud"};
#else
        const std::vector<std::string> expected{"tile", "sprite", "screen", "hud"};
#endif
        CHECK(fixture.frame.calls == expected);
    }

    TEST_CASE("a centred text starts half its width to the left, on a whole pixel - another at its position (EI04)")
    {
        TextRenderComponent text{"-12"};
        CHECK(textLeft(text, 100.25f, 31.f) == 100.25f);
        text.centred = true;
        CHECK(textLeft(text, 100.25f, 30.f) == 85.f);
        CHECK(textLeft(text, 100.f, 31.f) == std::round(84.5f));
        CHECK(textLeft(text, 100.f, 0.f) == 100.f);
        text.stretchX = 1.5f; // drawn 60 px wide
        CHECK(textLeft(text, 100.f, 40.f) == 70.f);
    }

    TEST_CASE("a text's shadow is drawn just before it, a pixel down and right, and fades with it (EI04)")
    {
        Fixture fixture;
        Registry &registry = fixture.session->world().registry();
        const EntityID id = registry.collect<TextRenderComponent>().at(0);
        const PositionComponent at = *registry.get<PositionComponent>(id);
        TextRenderComponent &text = *registry.get<TextRenderComponent>(id);
        text.color = engine::Color{255, 200, 40, 100};
        text.characterSize = 22;

        fixture.drawWorld(FontHandle{1});
        REQUIRE(fixture.frame.texts.size() == 1); // no edge: the text alone
        CHECK(fixture.frame.texts[0].outline == engine::TextOutline{});

        text.edge = TextEdge::Shadow;
        text.stretchX = 1.5f;
        fixture.drawWorld(FontHandle{1});
        REQUIRE(fixture.frame.texts.size() == 2);
        const engine::ResolvedText &shadow = fixture.frame.texts[0];
        const engine::ResolvedText &front = fixture.frame.texts[1];
        CHECK(shadow.text == front.text);
        CHECK(shadow.characterSize == 22);
        CHECK(shadow.stretchX == 1.5f); // as wide as its text
        CHECK(front.stretchX == 1.5f);
        CHECK(shadow.position == Vec2f{at.x + 1.f, at.y + 1.f});
        CHECK(shadow.color.r < 60); // dark
        CHECK(shadow.color.a == 100);
        CHECK(front.position == Vec2f{at.x, at.y});
        CHECK(front.color == text.color);
        CHECK(front.outline == engine::TextOutline{});
    }

    TEST_CASE("a text's border is 1 px, dark, and fades with it - it needs no shadow (EI04)")
    {
        Fixture fixture;
        Registry &registry = fixture.session->world().registry();
        const EntityID id = registry.collect<TextRenderComponent>().at(0);
        const PositionComponent at = *registry.get<PositionComponent>(id);
        TextRenderComponent &text = *registry.get<TextRenderComponent>(id);
        text.color.a = 100;
        text.edge = TextEdge::Border;

        fixture.drawWorld(FontHandle{1});
        REQUIRE(fixture.frame.texts.size() == 1);
        const engine::ResolvedText &drawn = fixture.frame.texts[0];
        CHECK(drawn.position == Vec2f{at.x, at.y});
        CHECK(drawn.color == text.color);
        CHECK(drawn.outline.thickness == 1.f);
        CHECK(drawn.outline.color.r < 60); // dark
        CHECK(drawn.outline.color.a == 100);
    }

    TEST_CASE("a sprite with an elevation is drawn raised by its z, at its ground depth while over the ground")
    {
        Fixture fixture;
        Registry &registry = fixture.session->world().registry();
        const EntityID player = fixture.session->player();
        const PositionComponent position = fixture.playerPosition();
        fixture.addBox();
        ElevationComponent &elevation = registry.add<ElevationComponent>(player);

        CHECK(fixture.drawnOrder() == std::vector<std::string>{"player", "box"}); // z 0: as without one
        CHECK(fixture.frame.sprites[0].position == Vec2f{position.x, position.y});

        elevation.z = 20.f;
        CHECK(fixture.drawnOrder() == std::vector<std::string>{"player", "box"}); // the box is still in front
        CHECK(fixture.frame.sprites[0].position == Vec2f{position.x, position.y - 20.f});
    }

    TEST_CASE("an effect's sprite is raised by its pose, and stretched, turned and mirrored around its raised position")
    {
        Fixture f;
        Registry &registry = f.session->world().registry();
        const PositionComponent at = f.playerPosition();
        const EntityID effect = registry.create();
        registry.add<PositionComponent>(effect, at.x, at.y + 10.f);
        registry.add<SpriteAssetComponent>(effect, "fx", RenderLayer::Characters, 2.f);
        registry.add<SpriteFrameComponent>(effect, "fx", "fx.png", IntRect{{0, 0}, {30, 10}}, 30).offset = {0.f, 3.f};
        registry.add<EffectPoseComponent>(effect, EffectPoseComponent{8.f, 45.f, true, 0.6f});
        f.drawWorld(FontHandle{});

        REQUIRE(f.frame.sprites.size() == 2);
        const SpriteDraw &drawn = f.frame.sprites[1];
        CHECK(drawn.position == Vec2f{at.x, at.y + 2.f + 6.f});
        CHECK(drawn.pivot == Vec2f{at.x, at.y + 2.f});
        CHECK(drawn.rotation == 45.f);
        CHECK(drawn.mirrored);
        CHECK(drawn.stretchX == 0.6f);
        CHECK(f.frame.sprites[0].rotation == 0.f); // the player's
        CHECK_FALSE(f.frame.sprites[0].mirrored);
        CHECK(f.frame.sprites[0].stretchX == 1.f);
    }

    TEST_CASE("an effect cut in two by its pose draws the rows above the line and those below it, where the whole would")
    {
        Fixture f;
        Registry &registry = f.session->world().registry();
        const PositionComponent at = f.playerPosition();
        const auto add = [&](EffectPart part, float cut)
        {
            const EntityID effect = registry.create();
            registry.add<PositionComponent>(effect, at.x, at.y + 10.f);
            registry.add<SpriteAssetComponent>(effect, "fx", RenderLayer::Characters, 2.f);
            registry.add<SpriteFrameComponent>(effect, "fx", "fx.png", IntRect{{30, 20}, {30, 10}}, 30).offset = {0.f, 3.f};
            registry.add<EffectPoseComponent>(effect, EffectPoseComponent{.z = 8.f, .part = part, .cut = cut});
        };
        // The line is 4 px above the position and the sprite's bottom 6 below it: 5 rows of 2 px.
        add(EffectPart::Above, 4.f);
        add(EffectPart::Below, 4.f);
        add(EffectPart::Above, 100.f); // nothing of it is above
        f.drawWorld(FontHandle{});
        REQUIRE(f.frame.sprites.size() == 3); // the player's and the two
        bool above = false;
        bool below = false;
        for (std::size_t i = 1; i < 3; ++i)
        {
            const SpriteDraw &drawn = f.frame.sprites[i];
            const bool isAbove = drawn.textureRect.position.y == 20;
            (isAbove ? above : below) = true;
            CHECK(drawn.textureRect == IntRect{{30, isAbove ? 20 : 25}, {30, 5}});
            CHECK(drawn.position == Vec2f{at.x, at.y + 2.f + (isAbove ? -4.f : 6.f)});
        }
        CHECK(above);
        CHECK(below);
    }

    TEST_CASE("a sprite over a box, or on its top, is drawn in front of the box")
    {
        Fixture fixture;
        Registry &registry = fixture.session->world().registry();
        const EntityID player = fixture.session->player();
        const float boxDepth = fixture.addBox();
        ElevationComponent &elevation = registry.add<ElevationComponent>(player);
        elevation.floor = Floor{12.f, boxDepth}; // what MovementSystem finds over the box's top

        elevation.z = 30.f; // in the air above it
        CHECK(fixture.drawnOrder() == std::vector<std::string>{"box", "player"});
        elevation.z = 12.f; // standing on it
        CHECK(fixture.drawnOrder() == std::vector<std::string>{"box", "player"});
    }

    TEST_CASE("of one who is away nothing is drawn: no sprite, shadow or box (D148)")
    {
        Fixture fixture;
        fixture.config.shadow = ShadowConfig{"fx", "shadow"};
        Registry &registry = fixture.session->world().registry();
        const auto counts = [&]
        {
            fixture.drawWorld(FontHandle{1});
            return std::vector<std::size_t>{fixture.frame.sprites.size(), fixture.frame.debugRects.size()};
        };
        const std::vector<std::size_t> without = counts();

        const PositionComponent at = fixture.playerPosition();
        const EntityID wild = registry.create();
        registry.add<PositionComponent>(wild, at.x + 60.f, at.y);
        registry.add<SpriteAssetComponent>(wild, "box", RenderLayer::Characters);
        registry.add<SpriteFrameComponent>(wild, "box", "box.png", IntRect{{0, 0}, {30, 10}}, 16);
        registry.add<CollisionComponent>(wild, 0.f, 0.f, 20.f, 10.f);
        registry.add<ElevationComponent>(wild);
        const std::vector<std::size_t> with = counts();
        REQUIRE(with[0] == without[0] + 2); // the sprite and its shadow

        SpatialIndex spatial;
        const SessionNavigation navigation{fixture.session->activeMap(), registry, spatial};
        REQUIRE(Presence::leave(registry, spatial, wild));
        CHECK(counts() == without);
        REQUIRE(Presence::comeBack(registry, spatial, navigation, wild, 0.f));
        CHECK(counts() == with);
    }

    TEST_CASE("one that fainted is drawn as before, shadow included, and neither while it is hidden in a blink (D176)")
    {
        Fixture fixture;
        fixture.config.shadow = ShadowConfig{"fx", "shadow"};
        Registry &registry = fixture.session->world().registry();
        fixture.drawWorld(FontHandle{});
        const std::size_t without = fixture.frame.sprites.size();

        const PositionComponent at = fixture.playerPosition();
        const EntityID wild = registry.create();
        registry.add<PositionComponent>(wild, at.x + 60.f, at.y);
        registry.add<SpriteAssetComponent>(wild, "box", RenderLayer::Characters);
        registry.add<SpriteFrameComponent>(wild, "box", "box.png", IntRect{{0, 0}, {30, 10}}, 16);
        registry.add<CollisionComponent>(wild, 0.f, 0.f, 12.f, 10.f);
        registry.add<ElevationComponent>(wild).z = 6.f;
        fixture.drawWorld(FontHandle{});
        const std::vector<SpriteDraw> alive = fixture.frame.sprites;
        REQUIRE(alive.size() == without + 2); // the sprite and its shadow

        FaintEffect::spawn(registry, fixture.loaded.assets, wild, fixture.config.battle);
        registry.destroy(wild);
        fixture.drawWorld(FontHandle{});
        REQUIRE(fixture.frame.sprites.size() == alive.size());
        for (std::size_t i = 0; i < alive.size(); ++i)
        {
            CAPTURE(i);
            CHECK(fixture.frame.sprites[i].position == alive[i].position);
            CHECK(fixture.frame.sprites[i].scale == alive[i].scale);
            CHECK(fixture.frame.sprites[i].textureRect == alive[i].textureRect);
        }
        LifetimeSystem::update(registry, 0.25f); // in its first blink
        fixture.drawWorld(FontHandle{});
        CHECK(fixture.frame.sprites.size() == without);
        LifetimeSystem::update(registry, 0.12f);
        fixture.drawWorld(FontHandle{});
        CHECK(fixture.frame.sprites.size() == alive.size());
    }

    TEST_CASE("one who was just hit is drawn white, and with a SpriteFlashComponent too the whiter of the two counts (D190)")
    {
        Fixture fixture;
        Registry &registry = fixture.session->world().registry();
        const PositionComponent at = fixture.playerPosition();
        const EntityID wild = registry.create();
        registry.add<PositionComponent>(wild, at.x + 60.f, at.y);
        registry.add<SpriteAssetComponent>(wild, "box", RenderLayer::Characters);
        registry.add<SpriteFrameComponent>(wild, "box", "box.png", IntRect{{0, 0}, {30, 10}}, 16);
        registry.add<ActionComponent>(wild);
        // Of the sprite `width` wide: 30 the wild one's, 16 the player's.
        const auto flashOf = [&](int width)
        {
            fixture.drawWorld(FontHandle{});
            const auto drawn = std::ranges::find_if(fixture.frame.sprites, [width](const SpriteDraw &sprite)
                                                    { return sprite.textureRect.size.x == width; });
            REQUIRE(drawn != fixture.frame.sprites.end());
            return drawn->flash;
        };
        CHECK(flashOf(30) == 0.f);
        (void)ActorAction::hurt(*registry.get<ActionComponent>(wild), fixture.config.battle.hurtTime);
        CHECK(flashOf(30) == 1.f);
        CHECK(flashOf(16) == 0.5f); // the player, as in an evolution and not hit
        registry.add<SpriteFlashComponent>(wild, 0.25f);
        CHECK(flashOf(30) == 1.f);
        ActorAction::recover(*registry.get<ActionComponent>(wild), 0.1f); // past the flash, still hurt
        CHECK(flashOf(30) == 0.25f);
    }

    TEST_CASE("the shadow is drawn at the floor under its entity, as wide as its footprint, half as wide at the jump's height")
    {
        Fixture fixture;
        fixture.config.shadow = ShadowConfig{"fx", "shadow"};
        Registry &registry = fixture.session->world().registry();
        const EntityID player = fixture.session->player();
        const PositionComponent position = fixture.playerPosition();
        const float boxDepth = fixture.addBox();
        ElevationComponent &elevation = registry.add<ElevationComponent>(player);
        // The player's footprint: 16 x 16 px, centred 8 px left of and 24 px above its position.
        const Vec2f centre{position.x - 8.f, position.y - 24.f};
        const float jumpHeight = fixture.config.jump.height * TestSession::kTileSize; // 32 px

        // On the ground: under every character, its frame's centre on the footprint's.
        CHECK(fixture.drawnOrder() == std::vector<std::string>{"shadow", "player", "box"});
        CHECK(fixture.shadow().scale == doctest::Approx(0.8f)); // 16 px wide
        CHECK(fixture.shadow().bounds().position.x == doctest::Approx(centre.x - 8.f));
        CHECK(fixture.shadow().bounds().position.y == doctest::Approx(centre.y - 3.2f));

        // In the air it stays on the ground and shrinks: 3/4 at half the jump's height, 1/2 at it and above.
        elevation.z = jumpHeight / 2.f;
        CHECK(fixture.drawnOrder() == std::vector<std::string>{"shadow", "player", "box"});
        CHECK(fixture.shadow().scale == doctest::Approx(0.6f));
        CHECK(fixture.shadow().bounds().position.y + fixture.shadow().bounds().size.y / 2.f ==
              doctest::Approx(centre.y));
        elevation.z = jumpHeight;
        fixture.drawWorld(FontHandle{});
        CHECK(fixture.shadow().scale == doctest::Approx(0.4f));
        elevation.z = 2.f * jumpHeight;
        fixture.drawWorld(FontHandle{});
        CHECK(fixture.shadow().scale == doctest::Approx(0.4f));

        // On a top: raised to it, in front of the box and behind its entity.
        elevation.floor = Floor{12.f, boxDepth};
        elevation.z = 12.f;
        CHECK(fixture.drawnOrder() == std::vector<std::string>{"box", "shadow", "player"});
        CHECK(fixture.shadow().scale == doctest::Approx(0.8f));
        CHECK(fixture.shadow().bounds().position.y + fixture.shadow().bounds().size.y / 2.f ==
              doctest::Approx(centre.y - 12.f));
    }

    TEST_CASE("an entity without an elevation has no shadow, and there is none without a configured one")
    {
        Fixture fixture;
        fixture.config.shadow = ShadowConfig{"fx", "shadow"};
        fixture.addBox();
        CHECK(fixture.drawnOrder() == std::vector<std::string>{"player", "box"}); // the player has none yet

        fixture.session->world().registry().add<ElevationComponent>(fixture.session->player());
        fixture.config.shadow = ShadowConfig{};
        CHECK(fixture.drawnOrder() == std::vector<std::string>{"player", "box"});
    }

    TEST_CASE("a dropped item is drawn raised while it bounces, over a shadow as wide as its picture, and plain after it (D195)")
    {
        Fixture fixture;
        fixture.config.shadow = ShadowConfig{"fx", "shadow"};
        fixture.addBox(); // stands for the item: a picture of 30 x 10 px, 10 px below the player
        Registry &registry = fixture.session->world().registry();
        const PositionComponent player = fixture.playerPosition();
        const Vec2f at{player.x, player.y + 10.f};
        EntityID item;
        registry.each<SpriteAssetComponent>([&](EntityID id, const SpriteAssetComponent &)
        {
            if (id != fixture.session->player())
                item = id;
        });
        const auto foot = [&]
        {
            for (const SpriteDraw &sprite : fixture.frame.sprites)
                if (sprite.textureRect.size.x == 30)
                    return sprite.bounds().position.y + sprite.bounds().size.y;
            FAIL("no item drawn");
            return 0.f;
        };

        registry.add<DropBounceComponent>(item, DropBounceComponent{0.1f, 16.f});
        CHECK(fixture.drawnOrder() == std::vector<std::string>{"shadow", "player", "box"}); // its depth stays
        CHECK(foot() == doctest::Approx(at.y - 16.f));
        CHECK(fixture.shadow().scale == doctest::Approx(1.5f * 0.75f)); // 30 px, 3/4 at half the jump's height
        const FloatRect shadow = fixture.shadow().bounds();
        CHECK(shadow.position.x + shadow.size.x / 2.f == doctest::Approx(at.x));
        CHECK(shadow.position.y + shadow.size.y / 2.f == doctest::Approx(at.y - 6.f)); // 12 px high on the ground

        registry.remove<DropBounceComponent>(item);
        CHECK(fixture.drawnOrder() == std::vector<std::string>{"player", "box"});
        CHECK(foot() == doctest::Approx(at.y));
    }

    TEST_CASE("a thrown ball is drawn raised and turned around its middle, over a shadow on the ground (WP08)")
    {
        Fixture fixture;
        fixture.config.shadow = ShadowConfig{"fx", "shadow"};
        Registry &registry = fixture.session->world().registry();
        const PositionComponent player = fixture.playerPosition();
        const EntityID ball = registry.create();
        registry.add<PositionComponent>(ball, player.x, player.y + 10.f);
        registry.add<SpriteAssetComponent>(ball, "ball", RenderLayer::Characters);
        registry.add<SpriteFrameComponent>(ball, "ball", "ball.png", IntRect{{0, 0}, {30, 10}}, 16);
        ThrownBallComponent &thrown = registry.add<ThrownBallComponent>(ball);
        thrown.z = 40.f;
        thrown.rotation = 90.f;

        CHECK(fixture.drawnOrder() == std::vector<std::string>{"shadow", "player", "box"}); // by its place on the ground
        const SpriteDraw &drawn = fixture.frame.sprites.back();
        CHECK(drawn.position == Vec2f{player.x, player.y + 10.f - 40.f});
        CHECK(drawn.rotation == 90.f);
        CHECK(drawn.pivot == Vec2f{player.x, player.y + 10.f - 40.f - 5.f});
        const FloatRect shadow = fixture.shadow().bounds();
        CHECK(shadow.position.x + shadow.size.x / 2.f == doctest::Approx(player.x));
        CHECK(shadow.position.y > player.y - 10.f);
    }

    TEST_CASE("a caught Pokemon is drawn red and smaller on its way into the ball, with its shadow (D228)")
    {
        Fixture fixture;
        fixture.config.shadow = ShadowConfig{"fx", "shadow"};
        Registry &registry = fixture.session->world().registry();
        const PositionComponent player = fixture.playerPosition();
        const Vec2f at{player.x, player.y + 10.f};
        const EntityID picture = registry.create();
        registry.add<PositionComponent>(picture, at.x, at.y);
        registry.add<SpriteAssetComponent>(picture, "wild", RenderLayer::Characters);
        registry.add<SpriteFrameComponent>(picture, "wild", "wild.png", IntRect{{0, 0}, {30, 10}}, 16);
        registry.add<ElevationComponent>(picture);
        registry.add<CaughtComponent>(picture, Vec2f{at.x + 40.f, at.y - 20.f}, 0.5f,
                                      engine::AABB{at.x - 8.f, at.y - 16.f, 16.f, 16.f});
        registry.add<LifetimeComponent>(picture).remainingSeconds = 0.25f; // a quarter of the way

        CHECK(fixture.drawnOrder() == std::vector<std::string>{"shadow", "player", "box"});
        const SpriteDraw &drawn = fixture.frame.sprites.back();
        CHECK(drawn.flash == 1.f);
        CHECK(drawn.flashColor == CatchEffect::kColor);
        CHECK(drawn.scale == doctest::Approx(0.75f));
        CHECK(drawn.position.x == doctest::Approx(at.x + 10.f));
        CHECK(drawn.position.y == doctest::Approx(at.y - 5.f));
        const FloatRect shadow = fixture.shadow().bounds();
        CHECK(shadow.size.x == doctest::Approx(12.f)); // of 16
        CHECK(shadow.position.x + shadow.size.x / 2.f == doctest::Approx(at.x));
        CHECK(fixture.frame.sprites[1].flashColor == engine::Color::White); // the player's is as before
    }

    TEST_CASE("only a Debug build draws the box a move hits with, and not with the colliders' debug rects")
    {
        Fixture fixture;
        fixture.drawWorld(FontHandle{});
        const std::size_t bars = fixture.frame.bars.size();
        const std::size_t debugRects = fixture.frame.debugRects.size();

        Registry &registry = fixture.session->world().registry();
        const PositionComponent at = fixture.playerPosition();
        const EntityID shot = registry.create();
        registry.add<PositionComponent>(shot, at.x, at.y);
        registry.add<ProjectileComponent>(shot).shape = ProjectileShape{100.f, 100.f, 8.f, 8.f};
        fixture.drawWorld(FontHandle{});
#ifdef ENGINE_DEBUG
        CHECK(fixture.frame.bars.size() == bars + 8); // the sides of its bottom and its top
#else
        CHECK(fixture.frame.bars.size() == bars);
#endif
        CHECK(fixture.frame.debugRects.size() == debugRects);
    }

#ifdef ENGINE_DEBUG
    TEST_CASE("in Debug a collider's footprint is outlined, and its top too when it has a height")
    {
        Fixture fixture;
        const PositionComponent position = fixture.playerPosition();
        fixture.addBox(6.f);
        fixture.drawWorld(FontHandle{});
        // The player's (unbounded), then the box's footprint and its top 6 px up.
        const FloatRect box{{position.x - 10.f, position.y + 10.f - 10.f}, {20.f, 10.f}};
        REQUIRE(fixture.frame.debugRects.size() == 3);
        CHECK(fixture.frame.debugRects[1] == box);
        CHECK(fixture.frame.debugRects[2] == FloatRect{box.position - Vec2f{0.f, 6.f}, box.size});
    }
#endif
}

} // namespace pokemon_rpg
