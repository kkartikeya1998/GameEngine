// Tests for GameplayRenderer (pokemon_rpg/state/GameplayRenderer.h, R12): the
// order in which one gameplay frame reaches the backend, on the scene "start"
// of fixtures/session/ (see TestSession.h), through a RenderSystem with a
// recording backend. The fixture's images (and the player's "player.png") don't
// exist, so tiles and sprites use the cache's placeholder texture. The clip
// offsets use the set "hero" of fixtures/clip_offsets/; the shadow is the frame
// "shadow" (20 x 8 px) of the fixture's sheet "fx". A battle with a venue is the one
// against the led team of TestTeam.h.
#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "TestPresenter.h"
#include "TestSession.h"
#include "TestTeam.h"
#include "TestAssets.h"
#include "engine/assets/FileSystemAssetResolver.h"
#include "engine/ecs/components/AnimationComponent.h"
#include "engine/ecs/components/CameraComponent.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/SpriteFrameComponent.h"
#include "engine/ecs/systems/AnimationSystem.h"
#include "engine/input/InputManager.h"
#include "engine/render/IRenderer.h"
#include "engine/render/RenderSystem.h"
#include "engine/resources/ResourceCache.h"
#include "engine/time/FrameTime.h"
#include "pokemon_rpg/content/metadata/Species.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"
#include "pokemon_rpg/ecs/battle/CreatureComponent.h"
#include "pokemon_rpg/ecs/battle/HealthBarComponent.h"
#include "pokemon_rpg/ecs/battle/TeamComponent.h"
#include "pokemon_rpg/ecs/battle/ProjectileComponent.h"
#include "pokemon_rpg/ecs/graphics/EffectPoseComponent.h"
#include "pokemon_rpg/ecs/graphics/FaintEffect.h"
#include "pokemon_rpg/ecs/graphics/SpriteFlashComponent.h"
#include "pokemon_rpg/ecs/graphics/SpriteDepth.h"
#include "pokemon_rpg/ecs/graphics/TextRenderComponent.h"
#include "pokemon_rpg/ecs/health/HealthComponent.h"
#include "pokemon_rpg/ecs/lifetime/LifetimeSystem.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"
#include "pokemon_rpg/ecs/presence/Presence.h"
#include "pokemon_rpg/events/InteractionEvents.h"
#include "pokemon_rpg/session/GameSession.h"
#include "pokemon_rpg/session/SessionNavigation.h"
#include "pokemon_rpg/world/SpatialIndex.h"
#include "pokemon_rpg/world/Volume.h"
#include "pokemon_rpg/state/BattleFadeRenderer.h"
#include "pokemon_rpg/state/GameplayRenderer.h"

namespace pokemon_rpg
{
using engine::AnimationComponent;
using engine::AnimationSystem;
using engine::CameraComponent;
using engine::CameraView;
using engine::CollisionComponent;
using engine::Color;
using engine::EntityID;
using engine::EventBus;
using engine::FileSystemAssetResolver;
using engine::FloatRect;
using engine::FontHandle;
using engine::FrameTime;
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
        std::vector<SpriteDraw> sprites;    // the same sprites, whole
        std::vector<FloatRect> bars;        // the world rects that aren't the aim marker, in order
        std::vector<FloatRect> debugRects;  // in order
        std::vector<engine::RingDraw> rings; // in order
        int hudRects = 0;                   // the screen rects
        std::optional<Color> cover;         // the last screen rect that covers the whole screen
        std::vector<std::string> hudTexts;  // the screen texts, in order

        void add(const std::string &call)
        {
            if (calls.empty() || calls.back() != call)
                calls.push_back(call);
        }
    };

    // Names each draw: "tile" (a top-left sprite), "sprite" (a bottom-centred
    // one), "ring", "bar", "aim", "text", "debug", "screen" (the switch to screen
    // space), "hud" (a screen rect) and "hud text".
    class FrameRecorder : public IRenderer
    {
    public:
        explicit FrameRecorder(Frame &frame) : frame_(frame) {}

        void clear() override {}
        void beginWorldView(const CameraView &view) override
        {
            frame_.worldView = view;
            screen_ = false; // a new frame starts in the world
        }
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
                frame_.sprites.push_back(sprite);
            }
        }
        void drawDebugRect(float x, float y, float width, float height) override
        {
            frame_.add("debug");
            frame_.debugRects.push_back(FloatRect{{x, y}, {width, height}});
        }
        void drawRect(float x, float y, float width, float height, Color color, bool screenSpace) override
        {
            frame_.add(screenSpace ? "hud" : color == kAimColor ? "aim" : "bar");
            if (screenSpace)
            {
                ++frame_.hudRects;
                if (x == 0.f && y == 0.f && width == viewportSize().x && height == viewportSize().y)
                    frame_.cover = color;
            }
            else if (color != kAimColor)
                frame_.bars.push_back(FloatRect{{x, y}, {width, height}});
        }
        void drawRing(const engine::RingDraw &ring) override
        {
            frame_.add("ring");
            frame_.rings.push_back(ring);
        }
        void drawText(const ResolvedText &text) override
        {
            frame_.add(screen_ ? "hud text" : "text");
            if (screen_)
                frame_.hudTexts.push_back(text.text);
        }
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
        config.battle.ending = 0.f;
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
            draw(FontHandle{});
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
            draw(FontHandle{});
            REQUIRE(frame.spritePositions.size() == 1);
            return frame.spritePositions.front();
        }

        // Starts the player's battle against a wild charmander beside it.
        void startBattle()
        {
            Registry &registry = session->world().registry();
            const PositionComponent at = playerPosition();
            const EntityID wild = registry.create();
            registry.add<PositionComponent>(wild, at.x, at.y);
            registry.add<CreatureComponent>(wild, loaded.assets.handle<Species>("charmander"), 3);
            registry.add<HealthComponent>(wild, 10, 10);
            events.publish(InteractionRequested::one(session->player(), wild, "battleThenGift"));
            events.dispatch();
            REQUIRE(session->battles().isRunning());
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

    // The session on "start" of TestTeam.h, without images: the world's rects are
    // the field's and the health bars.
    struct TeamFixture
    {
        TestTeam team;
        EventBus events;
        GameConfig config = testConfig(); // fades of 0.3 s, 1 s to send out
        TestPresenter presenter;
        GameSession session;
        Registry &registry = session.world().registry();
        FileSystemAssetResolver resolver{""};
        ResourceCache resources{resolver};
        InputManager input;
        Frame frame;
        RenderSystem renderSystem{std::make_unique<FrameRecorder>(frame), resources, TestSession::kTileSize};
        GameplayRenderer renderer{resources, team.loaded.assets, input, config};

        explicit TeamFixture(const std::string &folder)
            : team(folder),
              session(SessionDeps{team.loaded.assets, events, config, team.loaded.random, presenter, presenter, team.content},
                      "start")
        {
            tick();
        }

        const BattleDirector &battles() const { return session.battles(); }

        void tick()
        {
            FrameTime time;
            time.dt = time.fixedDt = 1.0 / 60.0;
            time.fixedSteps = 1;
            session.tick(time, {});
            events.dispatch();
        }

        // One frame later, drawn with a font.
        void next()
        {
            tick();
            draw();
        }

        void draw()
        {
            frame = Frame{};
            renderSystem.beginFrame();
            renderer.render(renderSystem, session, FontHandle{1}); // the recorder never looks the font up
            renderSystem.endFrame();
        }

        void startBattle()
        {
            const std::vector<EntityID> leaders = registry.collect<TeamComponent>();
            REQUIRE(leaders.size() == 1);
            events.publish(InteractionRequested::one(session.player(), leaders.front(), "battleThenGift"));
            events.dispatch();
            REQUIRE(battles().phase() == BattlePhase::Intro);
        }

        void faint(EntityID id) { registry.get<HealthComponent>(id)->currentHP = 0; }

        bool drawn(const char *call) const
        {
            return std::ranges::find(frame.calls, std::string(call)) != frame.calls.end();
        }

        // Checks the frame drawn last against the phase it was drawn in; how opaque its fade is.
        int checkFade() const
        {
            const float opacity = BattleFadeRenderer::opacity(battles().phase(), battles().phaseProgress());
            const int expected = static_cast<int>(std::lround(255.f * opacity));
            REQUIRE(frame.cover.has_value() == (expected > 0));
            if (!frame.cover)
                return 0;
            CHECK(*frame.cover == Color{0, 0, 0, static_cast<std::uint8_t>(expected)});
            CHECK(frame.calls.back() == "hud"); // over the HUD's texts, which come after its bars
            REQUIRE(frame.calls.size() >= 2);
            CHECK(frame.calls[frame.calls.size() - 2] == "hud text");
            return frame.cover->a;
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

    TEST_CASE("during a battle the opponents' list follows the player HUD (D134)")
    {
        Fixture fixture;
        const auto label = [&](const char *species, int level)
        { return PlayerHudRenderer::label(fixture.loaded.assets.find<Species>(species)->name, level); };
        fixture.draw(FontHandle{1});
        CHECK(fixture.frame.hudTexts == std::vector<std::string>{label("bulbasaur", 5)});
        const int playerRects = fixture.frame.hudRects;

        fixture.startBattle();
        fixture.draw(FontHandle{1});
        CHECK(fixture.frame.hudTexts == std::vector<std::string>{label("bulbasaur", 5), label("charmander", 3)});
        CHECK(fixture.frame.hudRects == playerRects + 3); // the wild one's bar: outline, background, fill
        // Both parts share a layer and depth, where rects (no texture) come before texts (SortKey).
        const std::vector<std::string> &calls = fixture.frame.calls;
        REQUIRE(calls.size() >= 3);
        CHECK(std::vector<std::string>(calls.end() - 3, calls.end()) ==
              std::vector<std::string>{"screen", "hud", "hud text"});
    }

    TEST_CASE("during a battle its area is on the ground under the sprites, its outside over them and under the bars")
    {
        Fixture fixture;
        fixture.config.battle.areaLook.outside = Color{0, 0, 0, 120};
        fixture.draw(FontHandle{1});
        CHECK(fixture.frame.rings.empty()); // no battle

        fixture.startBattle();
        fixture.draw(FontHandle{1});
        const std::vector<std::string> &calls = fixture.frame.calls;
        REQUIRE(calls.size() >= 5);
        CHECK(std::vector<std::string>(calls.begin(), calls.begin() + 5) ==
              std::vector<std::string>{"tile", "ring", "sprite", "ring", "bar"});

        const PositionComponent at = fixture.playerPosition();
        const BattleArea area = fixture.session->battles().area().value();
        CHECK(area.center == Vec2f{at.x, at.y});
        REQUIRE(fixture.frame.rings.size() == 2);
        CHECK(fixture.frame.rings[0].center == area.center);
        CHECK(fixture.frame.rings[0].outerRadius == area.radius());
        CHECK(fixture.frame.rings[0].color == fixture.config.battle.areaLook.line);
        CHECK(fixture.frame.rings[1].innerRadius == area.radius());
        CHECK(fixture.frame.rings[1].color == Color{0, 0, 0, 120});
    }

    TEST_CASE("a battle with a venue fades the whole frame out and in, and its bars, marker and list wait for the field (D152)")
    {
        TeamFixture f("gameplay_renderer_team");
        f.draw();
        CHECK_FALSE(f.frame.cover.has_value());
        const std::size_t ownTexts = f.frame.hudTexts.size();
        CHECK(ownTexts == 1);

        // What belongs to the battle is drawn, with `listed` opponents, or nothing of it.
        const auto checkBattleParts = [&](std::size_t listed)
        {
            CHECK(f.frame.hudTexts.size() == ownTexts + listed);
            CHECK(f.drawn("aim") == (listed > 0));
            CHECK(f.frame.bars.empty() == (listed == 0));
        };

        f.startBattle();
        f.draw();
        CHECK(f.checkFade() == 0); // it only begins
        checkBattleParts(0);
        int last = 0;
        int frames = 0;
        for (; frames < 120 && !f.battles().atVenue(); ++frames)
        {
            f.next();
            const int now = f.checkFade();
            CHECK(now >= last);
            last = now;
            if (!f.battles().atVenue())
                checkBattleParts(0);
        }
        REQUIRE(f.battles().atVenue());
        CHECK(frames > 10);
        CHECK(last == 255); // the first frame with the field is black
        checkBattleParts(3);
        for (f.next(); f.battles().phase() == BattlePhase::Intro; f.next())
        {
            const int now = f.checkFade();
            CHECK(now <= last);
            last = now;
            checkBattleParts(3);
        }
        CHECK(last < 50);

        REQUIRE(f.battles().phase() == BattlePhase::Fighting);
        CHECK(f.checkFade() == 0);
        checkBattleParts(3);
        f.faint(f.battles().opponents().front().id);
        f.next();
        REQUIRE(f.battles().phase() == BattlePhase::SendOut);
        CHECK(f.checkFade() == 0);
        checkBattleParts(2);

        f.faint(f.session.player());
        f.next();
        REQUIRE(f.battles().phase() == BattlePhase::Outro);
        checkBattleParts(2);
        last = 0;
        for (; f.battles().atVenue(); f.next())
            last = f.checkFade();
        CHECK(last == 255); // the last frame with the field
        CHECK(f.checkFade() == 255);
        checkBattleParts(0); // everyone was released
        for (; f.battles().isRunning(); f.next())
            last = f.checkFade();
        CHECK(last < 50);
        CHECK_FALSE(f.frame.cover.has_value());
    }

    TEST_CASE("in the open world nothing is faded")
    {
        Fixture fixture;
        fixture.startBattle();
        fixture.draw(FontHandle{1});
        CHECK_FALSE(fixture.frame.cover.has_value());
    }

    TEST_CASE("the line at the next Pokemon is drawn after the HUD, only with a font")
    {
        Fixture fixture;
        const std::vector<std::string> names{"Charmander", "Bulbasaur"};
        const auto drawWith = [&](FontHandle font)
        {
            fixture.frame = Frame{};
            fixture.renderSystem.beginFrame();
            fixture.renderer.render(fixture.renderSystem, *fixture.session, font, std::nullopt,
                                    SendOutNoticeRenderer::Notice{names, 0.f});
            fixture.renderSystem.endFrame();
        };
        drawWith(fixture.resources.font("no_such_font.ttf")); // the placeholder: its texts have no width
        const std::vector<std::string> &texts = fixture.frame.hudTexts;
        REQUIRE(texts.size() == 3);
        CHECK(texts[1] == "Charmander joins in!");
        CHECK(texts[2] == "Bulbasaur joins in!");
        drawWith(FontHandle{});
        CHECK(fixture.frame.hudTexts.empty());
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
        f.draw(FontHandle{});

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
        f.draw(FontHandle{});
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

    TEST_CASE("of one who is away nothing is drawn: no sprite, shadow, health bar or box (D148)")
    {
        Fixture fixture;
        fixture.config.shadow = ShadowConfig{"fx", "shadow"};
        Registry &registry = fixture.session->world().registry();
        const auto counts = [&]
        {
            fixture.draw(FontHandle{1});
            return std::vector<std::size_t>{fixture.frame.sprites.size(), fixture.frame.bars.size(),
                                            fixture.frame.debugRects.size()};
        };
        const std::vector<std::size_t> without = counts();

        const PositionComponent at = fixture.playerPosition();
        const EntityID wild = registry.create();
        registry.add<PositionComponent>(wild, at.x + 60.f, at.y);
        registry.add<SpriteAssetComponent>(wild, "box", RenderLayer::Characters);
        registry.add<SpriteFrameComponent>(wild, "box", "box.png", IntRect{{0, 0}, {30, 10}}, 16);
        registry.add<CollisionComponent>(wild, 0.f, 0.f, 20.f, 10.f);
        registry.add<ElevationComponent>(wild);
        registry.add<HealthComponent>(wild, 10, 10);
        registry.add<CombatantComponent>(wild);
        registry.add<HealthBarComponent>(wild);
        const std::vector<std::size_t> with = counts();
        REQUIRE(with[0] == without[0] + 2); // the sprite and its shadow
        REQUIRE(with[1] > without[1]);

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
        fixture.draw(FontHandle{});
        const std::size_t without = fixture.frame.sprites.size();

        const PositionComponent at = fixture.playerPosition();
        const EntityID wild = registry.create();
        registry.add<PositionComponent>(wild, at.x + 60.f, at.y);
        registry.add<SpriteAssetComponent>(wild, "box", RenderLayer::Characters);
        registry.add<SpriteFrameComponent>(wild, "box", "box.png", IntRect{{0, 0}, {30, 10}}, 16);
        registry.add<CollisionComponent>(wild, 0.f, 0.f, 12.f, 10.f);
        registry.add<ElevationComponent>(wild).z = 6.f;
        fixture.draw(FontHandle{});
        const std::vector<SpriteDraw> alive = fixture.frame.sprites;
        REQUIRE(alive.size() == without + 2); // the sprite and its shadow

        FaintEffect::spawn(registry, fixture.loaded.assets, wild, fixture.config.battle);
        registry.destroy(wild);
        fixture.draw(FontHandle{});
        REQUIRE(fixture.frame.sprites.size() == alive.size());
        for (std::size_t i = 0; i < alive.size(); ++i)
        {
            CAPTURE(i);
            CHECK(fixture.frame.sprites[i].position == alive[i].position);
            CHECK(fixture.frame.sprites[i].scale == alive[i].scale);
            CHECK(fixture.frame.sprites[i].textureRect == alive[i].textureRect);
        }
        LifetimeSystem::update(registry, 0.25f); // in its first blink
        fixture.draw(FontHandle{});
        CHECK(fixture.frame.sprites.size() == without);
        LifetimeSystem::update(registry, 0.12f);
        fixture.draw(FontHandle{});
        CHECK(fixture.frame.sprites.size() == alive.size());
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
        fixture.draw(FontHandle{});
        CHECK(fixture.shadow().scale == doctest::Approx(0.4f));
        elevation.z = 2.f * jumpHeight;
        fixture.draw(FontHandle{});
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

    TEST_CASE("the health bar follows the sprite up by its z")
    {
        Fixture fixture;
        Registry &registry = fixture.session->world().registry();
        ElevationComponent &elevation = registry.add<ElevationComponent>(fixture.session->player());
        fixture.draw(FontHandle{});
        const std::vector<FloatRect> grounded = fixture.frame.bars;
        REQUIRE(grounded.size() == 3); // outline, background, fill

        elevation.z = 20.f;
        fixture.draw(FontHandle{});
        REQUIRE(fixture.frame.bars.size() == 3);
        for (std::size_t i = 0; i < 3; ++i)
        {
            CHECK(fixture.frame.bars[i].position.x == grounded[i].position.x);
            CHECK(fixture.frame.bars[i].position.y == doctest::Approx(grounded[i].position.y - 20.f));
            CHECK(fixture.frame.bars[i].size == grounded[i].size);
        }
    }

    TEST_CASE("only a Debug build draws the box a move hits with, and not with the colliders' debug rects")
    {
        Fixture fixture;
        fixture.draw(FontHandle{});
        const std::size_t bars = fixture.frame.bars.size();
        const std::size_t debugRects = fixture.frame.debugRects.size();

        Registry &registry = fixture.session->world().registry();
        const PositionComponent at = fixture.playerPosition();
        const EntityID shot = registry.create();
        registry.add<PositionComponent>(shot, at.x, at.y);
        registry.add<ProjectileComponent>(shot).shape = ProjectileShape{100.f, 100.f, 8.f, 8.f};
        fixture.draw(FontHandle{});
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
        fixture.draw(FontHandle{});
        // The player's (unbounded), then the box's footprint and its top 6 px up.
        const FloatRect box{{position.x - 10.f, position.y + 10.f - 10.f}, {20.f, 10.f}};
        REQUIRE(fixture.frame.debugRects.size() == 3);
        CHECK(fixture.frame.debugRects[1] == box);
        CHECK(fixture.frame.debugRects[2] == FloatRect{box.position - Vec2f{0.f, 6.f}, box.size});
    }
#endif
}

} // namespace pokemon_rpg
