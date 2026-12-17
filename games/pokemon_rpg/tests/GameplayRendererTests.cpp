// Tests for GameplayRenderer (pokemon_rpg/state/GameplayRenderer.h, R12): the
// order in which one gameplay frame reaches the backend, on the scene "start"
// of fixtures/session/ (see TestSession.h), through a RenderSystem with a
// recording backend. The fixture's images (and the player's "player.png") don't
// exist, so tiles and sprites use the cache's placeholder texture. The clip
// offsets use the set "hero" of fixtures/clip_offsets/.
#include <doctest/doctest.h>

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "TestPresenter.h"
#include "TestSession.h"
#include "TestAssets.h"
#include "engine/assets/FileSystemAssetResolver.h"
#include "engine/ecs/components/AnimationComponent.h"
#include "engine/ecs/components/CameraComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/SpriteFrameComponent.h"
#include "engine/ecs/systems/AnimationSystem.h"
#include "engine/input/InputManager.h"
#include "engine/render/IRenderer.h"
#include "engine/render/RenderSystem.h"
#include "engine/resources/ResourceCache.h"
#include "pokemon_rpg/content/metadata/Species.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"
#include "pokemon_rpg/ecs/battle/CreatureComponent.h"
#include "pokemon_rpg/ecs/battle/HealthBarComponent.h"
#include "pokemon_rpg/ecs/graphics/SpriteFlashComponent.h"
#include "pokemon_rpg/ecs/graphics/TextRenderComponent.h"
#include "pokemon_rpg/session/GameSession.h"
#include "pokemon_rpg/state/GameplayRenderer.h"

namespace pokemon_rpg
{
using engine::AnimationComponent;
using engine::AnimationSystem;
using engine::CameraComponent;
using engine::CameraView;
using engine::Color;
using engine::EntityID;
using engine::EventBus;
using engine::FileSystemAssetResolver;
using engine::FontHandle;
using engine::InputManager;
using engine::IntRect;
using engine::IRenderer;
using engine::PositionComponent;
using engine::Registry;
using engine::RenderAnchor;
using engine::RenderLayer;
using engine::RenderSystem;
using engine::ResolvedText;
using engine::ResourceCache;
using engine::SpriteAssetComponent;
using engine::SpriteDraw;
using engine::SpriteFrameComponent;
using engine::Vec2f;
using engine::WindowEvent;

namespace
{
    constexpr Color kAimColor{1, 2, 3, 255}; // no other part of the frame has it

    // What the backend was asked to draw, one name per run of equal draws.
    struct Frame
    {
        std::vector<std::string> calls;
        CameraView worldView;
        std::vector<float> spriteFlash; // of the CenterBottom sprites (entities), in order
        std::vector<Vec2f> spritePositions; // of the same sprites, in order

        void add(const std::string &call)
        {
            if (calls.empty() || calls.back() != call)
                calls.push_back(call);
        }
    };

    // Names each draw: "tile" (a top-left sprite), "sprite" (a bottom-centred
    // one), "bar", "aim", "text", "debug", "screen" (the switch to screen
    // space), "hud" (a screen rect) and "hud text".
    class FrameRecorder : public IRenderer
    {
    public:
        explicit FrameRecorder(Frame &frame) : frame_(frame) {}

        void clear() override {}
        void beginWorldView(const CameraView &view) override { frame_.worldView = view; }
        void setDefaultView() override
        {
            screen_ = true;
            frame_.add("screen");
        }
        void drawSprite(const SpriteDraw &sprite) override
        {
            if (sprite.anchor == RenderAnchor::TopLeft)
                frame_.add("tile");
            else
            {
                frame_.add("sprite");
                frame_.spriteFlash.push_back(sprite.flash);
                frame_.spritePositions.push_back(sprite.position);
            }
        }
        void drawDebugRect(float, float, float, float) override { frame_.add("debug"); }
        void drawRect(float, float, float, float, Color color, bool screenSpace) override
        {
            frame_.add(screenSpace ? "hud" : color == kAimColor ? "aim" : "bar");
        }
        void drawText(const ResolvedText &) override { frame_.add(screen_ ? "hud text" : "text"); }
        Vec2f viewportSize() const override { return {1024.f, 576.f}; }
        void present() override {}
        bool isOpen() const override { return true; }
        std::optional<WindowEvent> pollEvent() override { return std::nullopt; }

    private:
        Frame &frame_; // the test's, declared before the RenderSystem
        bool screen_ = false;
    };

    GameConfig testConfig()
    {
        GameConfig config;
        config.tileSize = TestSession::kTileSize;
        config.battle.aimMarker.color = kAimColor;
        return config;
    }

    // The session on "start", with every part of a frame: the player is a
    // sprite with a flash and a collider, in a battle (a combatant with a
    // health bar, so the aim marker shows), with a creature for the HUD, and a
    // text entity stands on it. The camera is centred on the player, and the
    // input has no window size, so the aim is the view's centre: the bar, the
    // marker and the text share their depth (the player's y) and keep the
    // order they were submitted in.
    struct Fixture
    {
        TestSession loaded;
        EventBus events;
        GameConfig config = testConfig();
        TestPresenter presenter; // outlives the session, as GameplayState's does
        std::unique_ptr<GameSession> session;
        FileSystemAssetResolver resolver{""};
        ResourceCache resources{resolver};
        InputManager input;
        Frame frame;
        RenderSystem renderSystem{std::make_unique<FrameRecorder>(frame), resources, TestSession::kTileSize};
        GameplayRenderer renderer{resources, loaded.assets, input, config};
        CameraView camera;

        Fixture()
        {
            session = std::make_unique<GameSession>(
                SessionDeps{loaded.assets, events, config, loaded.random, presenter, presenter, loaded.content},
                "start");
            Registry &registry = session->world().registry();
            const EntityID player = session->player();
            const PositionComponent position = *registry.get<PositionComponent>(player);

            registry.add<SpriteAssetComponent>(player, "player", RenderLayer::Characters);
            registry.add<SpriteFrameComponent>(player, "idle", "player.png", IntRect{{0, 0}, {16, 16}}, 16);
            registry.add<SpriteFlashComponent>(player, 0.5f);
            registry.add<CombatantComponent>(player);
            registry.add<HealthBarComponent>(player);
            registry.add<CreatureComponent>(player, loaded.assets.handle<Species>("bulbasaur"), 5);

            const EntityID text = registry.create();
            registry.add<PositionComponent>(text, position.x, position.y);
            registry.add<TextRenderComponent>(text, TextRenderComponent{"hello"});

            CameraComponent *cam = registry.get<CameraComponent>(session->camera());
            REQUIRE(cam != nullptr);
            cam->centerX = position.x;
            cam->centerY = position.y;
            cam->viewWidth = 1024.f;
            cam->viewHeight = 576.f;
            camera = CameraView{cam->centerX, cam->centerY, cam->viewWidth, cam->viewHeight};
        }

        PositionComponent playerPosition() const
        {
            return *session->world().registry().get<PositionComponent>(session->player());
        }

        // Where the player's sprite was drawn in a frame drawn now.
        Vec2f drawnPlayer()
        {
            draw(FontHandle{});
            REQUIRE(frame.spritePositions.size() == 1);
            return frame.spritePositions.front();
        }

        // One frame drawn with `font`; the view render returned.
        CameraView draw(FontHandle font)
        {
            frame = Frame{};
            renderSystem.beginFrame();
            const CameraView view = renderer.render(renderSystem, *session, font);
            renderSystem.endFrame();
            return view;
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
    TEST_CASE("a frame draws tiles, sprites, bars, the aim marker, text, then the HUD, and returns the camera view")
    {
        Fixture fixture;
        const CameraView view = fixture.draw(FontHandle{1}); // valid; the recorder never looks the font up

        CHECK(sameView(view, fixture.camera));
        CHECK(sameView(fixture.frame.worldView, fixture.camera));
#ifdef ENGINE_DEBUG
        // The player's collider box: the debug pass, after the world.
        const std::vector<std::string> expected{"tile", "sprite", "bar", "aim", "text", "debug", "screen", "hud",
                                                "hud text"};
#else
        const std::vector<std::string> expected{"tile", "sprite", "bar", "aim", "text", "screen", "hud",
                                                "hud text"};
#endif
        CHECK(fixture.frame.calls == expected);
        CHECK(fixture.frame.spriteFlash == std::vector<float>{0.5f});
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
        fixture.draw(FontHandle{});

#ifdef ENGINE_DEBUG
        const std::vector<std::string> expected{"tile", "sprite", "bar", "aim", "debug", "screen", "hud"};
#else
        const std::vector<std::string> expected{"tile", "sprite", "bar", "aim", "screen", "hud"};
#endif
        CHECK(fixture.frame.calls == expected);
    }
}

} // namespace pokemon_rpg
