// Tests for BattleHudRenderer (pokemon_rpg/state/BattleHudRenderer.h, battle_state
// BS06): what it adds to the frame GameplayRenderer draws, and where in it, on
// the session of FrameFixture.h. A battle with a venue is the one against the
// led team of TestTeam.h. When BattleState draws it: BattleStateTests.
#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "FrameFixture.h"
#include "TestTeam.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/physics/SpatialIndex.h"
#include "engine/time/FrameTime.h"
#include "pokemon_rpg/ecs/battle/TeamComponent.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"
#include "pokemon_rpg/ecs/presence/Presence.h"
#include "pokemon_rpg/session/SessionNavigation.h"
#include "pokemon_rpg/state/BattleFadeRenderer.h"

namespace pokemon_rpg
{
using engine::CollisionComponent;
using engine::Color;
using engine::EntityID;
using engine::EventBus;
using engine::FileSystemAssetResolver;
using engine::FloatRect;
using engine::FontHandle;
using engine::FrameTime;
using engine::InputManager;
using engine::PositionComponent;
using engine::Registry;
using engine::RenderSystem;
using engine::ResourceCache;
using engine::SpatialIndex;
using engine::Vec2f;

namespace
{
    // The session on "start" of TestTeam.h, without images: the world's rects are
    // the field's and the health bars.
    struct TeamFixture
    {
        TestTeam team;
        EventBus events;
        GameConfig config = frameConfig(); // fades of 0.3 s, 1 s to send out
        TestPresenter presenter;
        GameSession session;
        Registry &registry = session.world().registry();
        FileSystemAssetResolver resolver{""};
        ResourceCache resources{resolver};
        InputManager input;
        Frame frame;
        RenderSystem renderSystem{std::make_unique<FrameRecorder>(frame), resources, TestSession::kTileSize};
        GameplayRenderer renderer{resources, team.loaded.assets, config};
        BattleHudRenderer hud{team.loaded.assets, input, config};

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
            hud.render(renderSystem, session, FontHandle{1});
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
}

TEST_SUITE("BattleHudRenderer")
{
    TEST_CASE("a whole frame in a battle: the area is under the sprites, bars, marker and text over them, then the HUD")
    {
        FrameFixture fixture;
        fixture.startBattle();
        fixture.drawBoth(FontHandle{1}); // valid; the recorder never looks the font up
#ifdef ENGINE_DEBUG
        const std::vector<std::string> expected{"tile", "ring", "sprite", "bar", "aim", "text", "debug", "screen",
                                                "hud", "hud text"};
#else
        const std::vector<std::string> expected{"tile", "ring", "sprite", "bar", "aim", "text", "screen", "hud",
                                                "hud text"};
#endif
        CHECK(fixture.frame.calls == expected);

        fixture.drawBoth(FontHandle{});
        CHECK(fixture.frame.hudTexts.empty()); // the bars alone
        CHECK(fixture.frame.hudRects > 0);
    }

    TEST_CASE("a popup is drawn over the bars and the marker, however high it has risen (EI04)")
    {
        FrameFixture fixture;
        fixture.startBattle();
        Registry &registry = fixture.session->world().registry();
        for (const EntityID text : registry.collect<TextRenderComponent>())
            registry.destroy(text);
        const engine::PositionComponent at = fixture.playerPosition();
        fixture.session->popUp(fixture.session->player(), {at.x, at.y}, "-12", Color::White,
                               {16, TextEdge::Border}, 200.f);
        fixture.drawBoth(fixture.resources.font("no_such_font.ttf")); // a popup is centred, so its width is measured

        REQUIRE(fixture.frame.texts.size() == 1);
        const auto &calls = fixture.frame.calls;
        const auto text = std::ranges::find(calls, "text");
        REQUIRE(text != calls.end());
        CHECK(std::find(calls.begin(), text, "bar") != text);
        CHECK(std::find(calls.begin(), text, "aim") != text);
        CHECK(std::find(text, calls.end(), "bar") == calls.end());
        CHECK(std::find(text, calls.end(), "aim") == calls.end());
    }

    TEST_CASE("while the picture shakes the aim marker stays under the mouse, and the bars stay in the world (D191)")
    {
        FrameFixture fixture; // the input has no window size: the mouse is at the middle of the view
        fixture.startBattle();
        const auto middleOfMarker = [&fixture]
        {
            REQUIRE(fixture.frame.aim.has_value());
            const FloatRect &marker = *fixture.frame.aim;
            return Vec2f{marker.position.x + marker.size.x / 2.f, marker.position.y + marker.size.y / 2.f};
        };
        fixture.drawBoth(FontHandle{});
        CHECK(middleOfMarker() == Vec2f{fixture.camera.centerX, fixture.camera.centerY});
        const std::vector<FloatRect> bars = fixture.frame.bars;

        fixture.drawBoth(FontHandle{}, std::nullopt, Vec2f{6.f, -4.f});
        CHECK(fixture.frame.worldView.centerX == fixture.camera.centerX + 6.f);
        CHECK(middleOfMarker() == Vec2f{fixture.camera.centerX + 6.f, fixture.camera.centerY - 4.f});
        CHECK(fixture.frame.bars == bars);
    }

    TEST_CASE("without a battle nothing is drawn, whatever is left of one")
    {
        FrameFixture fixture; // the player is a combatant with a health bar
        fixture.drawWorld(FontHandle{1});
        const Frame world = fixture.frame;
        const std::vector<std::string> lines{"Charmander joins in!"};
        fixture.drawBoth(FontHandle{1}, SendOutNoticeRenderer::Notice{lines, 0.f});
        CHECK(fixture.frame.calls == world.calls);
        CHECK(fixture.frame.bars.size() == world.bars.size());
        CHECK(fixture.frame.hudRects == world.hudRects);
        CHECK(fixture.frame.hudTexts == world.hudTexts);
    }

    TEST_CASE("during a battle the opponents' list follows the player HUD (D134)")
    {
        FrameFixture fixture;
        const auto label = [&](const char *species, int level)
        { return PlayerHudRenderer::label(fixture.loaded.assets.find<Species>(species)->name, level); };
        fixture.drawBoth(FontHandle{1});
        CHECK(fixture.frame.hudTexts == std::vector<std::string>{label("bulbasaur", 5)});
        const int playerRects = fixture.frame.hudRects;

        fixture.startBattle();
        fixture.drawBoth(FontHandle{1});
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
        FrameFixture fixture;
        fixture.config.battle.areaLook.outside = Color{0, 0, 0, 120};
        fixture.drawBoth(FontHandle{1});
        CHECK(fixture.frame.rings.empty()); // no battle

        fixture.startBattle();
        fixture.drawBoth(FontHandle{1});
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
        FrameFixture fixture;
        fixture.startBattle();
        fixture.drawBoth(FontHandle{1});
        CHECK_FALSE(fixture.frame.cover.has_value());
    }

    TEST_CASE("the line at the next Pokemon is drawn after the HUD and the list, only with a font")
    {
        FrameFixture fixture;
        fixture.startBattle();
        const std::vector<std::string> lines{"Charmander joins in!", "Go, Bulbasaur!"};
        const SendOutNoticeRenderer::Notice notice{lines, 0.f};
        fixture.drawBoth(fixture.resources.font("no_such_font.ttf"), notice); // the placeholder: its texts have no width
        const std::vector<std::string> &texts = fixture.frame.hudTexts;
        REQUIRE(texts.size() == 4); // the player's and the opponent's names first
        CHECK(texts[2] == "Charmander joins in!");
        CHECK(texts[3] == "Go, Bulbasaur!");
        fixture.drawBoth(FontHandle{}, notice);
        CHECK(fixture.frame.hudTexts.empty());
    }

    TEST_CASE("in a battle a team of more than one shows how many can still fight (D231)")
    {
        FrameFixture fixture;
        PartyService &party = fixture.session->party();
        const EntityID player = fixture.session->player();
        fixture.session->world().registry().add<HealthComponent>(player, 10, 10);
        CreatureRecord other = CreatureRecord::make(fixture.loaded.assets, fixture.loaded.assets.handle<Species>("charmander"), 5);
        REQUIRE(party.add(player, other));
        other.health.currentHP = 0;
        REQUIRE(party.add(player, other));
        const auto shown = [&fixture]
        {
            fixture.drawBoth(FontHandle{1});
            return std::ranges::count(fixture.frame.hudTexts, std::string("Team 2/3"));
        };
        CHECK(shown() == 0); // no battle
        fixture.startBattle();
        CHECK(shown() == 1);
    }

    TEST_CASE("the health bar follows the sprite up by its z")
    {
        FrameFixture fixture;
        const EntityID wild = fixture.startBattle();
        Registry &registry = fixture.session->world().registry();
        registry.get<PositionComponent>(wild)->y += 10.f; // its bar is drawn after the player's
        ElevationComponent &elevation = registry.add<ElevationComponent>(fixture.session->player());
        fixture.drawBoth(FontHandle{});
        const std::vector<FloatRect> grounded = fixture.frame.bars;
        REQUIRE(grounded.size() == 6); // outline, background, fill of each

        elevation.z = 20.f;
        fixture.drawBoth(FontHandle{});
        REQUIRE(fixture.frame.bars.size() == 6);
        for (std::size_t i = 0; i < 6; ++i)
        {
            CAPTURE(i);
            const float raised = i < 3 ? 20.f : 0.f;
            CHECK(fixture.frame.bars[i].position.x == grounded[i].position.x);
            CHECK(fixture.frame.bars[i].position.y == doctest::Approx(grounded[i].position.y - raised));
            CHECK(fixture.frame.bars[i].size == grounded[i].size);
        }
    }

    TEST_CASE("one who is away has no health bar (D148)")
    {
        FrameFixture fixture;
        fixture.startBattle();
        fixture.drawBoth(FontHandle{});
        const std::size_t without = fixture.frame.bars.size();

        Registry &registry = fixture.session->world().registry();
        const PositionComponent at = fixture.playerPosition();
        const EntityID other = registry.create();
        registry.add<PositionComponent>(other, at.x + 60.f, at.y);
        registry.add<CollisionComponent>(other, 0.f, 0.f, 20.f, 10.f);
        registry.add<HealthComponent>(other, 10, 10);
        registry.add<CombatantComponent>(other);
        registry.add<HealthBarComponent>(other);
        fixture.drawBoth(FontHandle{});
        const std::size_t with = fixture.frame.bars.size();
        REQUIRE(with > without);

        SpatialIndex spatial;
        const SessionNavigation navigation{fixture.session->activeMap(), registry, spatial};
        REQUIRE(Presence::leave(registry, spatial, other));
        fixture.drawBoth(FontHandle{});
        CHECK(fixture.frame.bars.size() == without);
        REQUIRE(Presence::comeBack(registry, spatial, navigation, other, 0.f));
        fixture.drawBoth(FontHandle{});
        CHECK(fixture.frame.bars.size() == with);
    }
}

} // namespace pokemon_rpg
