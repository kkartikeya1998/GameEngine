// Tests for PlayerHudRenderer (pokemon_rpg/state/PlayerHudRenderer.h, E06): the
// player's name, level, HP bar (group_battle G06) and exp bar at the bottom
// left of the screen.
// Fixtures: tests/game/fixtures/creatures/ (bulbasaur, mediumFast).
#include <doctest/doctest.h>

#include <memory>
#include <optional>
#include <vector>

#include "TestAssets.h"
#include "engine/assets/AssetDatabase.h"
#include "engine/assets/FileSystemAssetResolver.h"
#include "engine/ecs/Registry.h"
#include "engine/render/IRenderer.h"
#include "engine/render/RenderSystem.h"
#include "engine/resources/ResourceCache.h"
#include "pokemon_rpg/content/metadata/Species.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/ecs/battle/CreatureComponent.h"
#include "pokemon_rpg/ecs/battle/Experience.h"
#include "pokemon_rpg/ecs/battle/ExperienceComponent.h"
#include "pokemon_rpg/ecs/health/HealthComponent.h"
#include "pokemon_rpg/state/PlayerHudRenderer.h"

namespace pokemon_rpg
{
using engine::AssetDatabase;
using engine::CameraView;
using engine::Color;
using engine::EntityID;
using engine::FileSystemAssetResolver;
using engine::FloatRect;
using engine::FontHandle;
using engine::IRenderer;
using engine::Registry;
using engine::RenderSystem;
using engine::ResolvedText;
using engine::ResourceCache;
using engine::SpriteDraw;
using engine::Vec2f;
using engine::WindowEvent;

namespace
{
    struct DrawnRect
    {
        FloatRect rect;
        Color color;
        bool screenSpace = false;
    };

    // Records the flat rects and the texts it is asked to draw.
    class HudRecorder : public IRenderer
    {
    public:
        HudRecorder(std::vector<DrawnRect> &rects, int &texts) : rects_(rects), texts_(texts) {}

        void clear() override {}
        void beginWorldView(const CameraView &) override {}
        void setDefaultView() override {}
        void drawSprite(const SpriteDraw &) override {}
        void drawDebugRect(float, float, float, float) override {}
        void drawRect(float x, float y, float w, float h, Color color, bool screenSpace) override
        {
            rects_.push_back({FloatRect{{x, y}, {w, h}}, color, screenSpace});
        }
        void drawRing(const engine::RingDraw &) override {}
        void drawText(const ResolvedText &) override { ++texts_; }
        Vec2f viewportSize() const override { return {1024.f, 576.f}; }
        void present() override {}
        bool isOpen() const override { return true; }
        std::optional<WindowEvent> pollEvent() override { return std::nullopt; }

    private:
        std::vector<DrawnRect> &rects_; // the test's, declared before the RenderSystem
        int &texts_;                    // likewise
    };

    // A player without components, and colours that tell the parts apart.
    struct HudFixture
    {
        std::vector<DrawnRect> rects; // of the last draw()
        int texts = 0;
        FileSystemAssetResolver resolver{""};
        ResourceCache resources{resolver};
        RenderSystem renderSystem{std::make_unique<HudRecorder>(rects, texts), resources, 16};
        std::unique_ptr<AssetDatabase> assets = TestAssets::makeAssets({"creatures"});
        PlayerHudConfig config;
        HealthBarConfig healthBar; // high above 0.5, mid above 0.2
        Registry registry;
        EntityID player = registry.create();

        HudFixture()
        {
            config.borderColor = Color{1, 1, 1, 255};
            config.background = Color{2, 2, 2, 255};
            config.fill = Color{3, 3, 3, 255};
        }

        void draw()
        {
            rects.clear();
            texts = 0;
            renderSystem.beginFrame();
            PlayerHudRenderer::submit(renderSystem, registry, *assets, player, FontHandle{}, config, healthBar);
            renderSystem.endFrame();
        }
    };
}

TEST_SUITE("PlayerHud")
{
    TEST_CASE("the bar is empty at a level's start, half full halfway to the next, and full at level 100")
    {
        // Fast: level 5 starts at 100 exp, level 6 at 172.
        REQUIRE(Experience::at(Growth::Fast, 5) == 100);
        REQUIRE(Experience::at(Growth::Fast, 6) == 172);
        CHECK(PlayerHudRenderer::expFraction(Growth::Fast, 5, 100) == 0.f);
        CHECK(PlayerHudRenderer::expFraction(Growth::Fast, 5, 136) == 0.5f);
        CHECK(PlayerHudRenderer::expFraction(Growth::Fast, 5, 171) == doctest::Approx(71.f / 72.f));
        CHECK(PlayerHudRenderer::expFraction(Growth::Fast, 5, 50) == 0.f);  // below the level's start: clamped
        CHECK(PlayerHudRenderer::expFraction(Growth::Fast, 5, 500) == 1.f); // past the next: clamped
        CHECK(PlayerHudRenderer::expFraction(Growth::MediumSlow, Experience::kMaxLevel,
                                             Experience::at(Growth::MediumSlow, Experience::kMaxLevel)) == 1.f);
    }

    TEST_CASE("the label is the name, two spaces and the level")
    {
        CHECK(PlayerHudRenderer::label("Squirtle", 5) == "Squirtle  Lv. 5");
    }

    TEST_CASE("the level-up notice sits a line above the name line, rises and fades over its second half")
    {
        const PlayerHudConfig config; // text 22; gap 4
        CHECK(PlayerHudRenderer::noticeText(6) == "Lv. 6!");
        const PlayerHudRenderer::HudLayout hud = PlayerHudRenderer::layout({1024.f, 576.f}, 1.f, 0.f, config);
        REQUIRE(hud.text == Vec2f{16.f, 516.f});
        CHECK(PlayerHudRenderer::noticePosition(hud, 0.f, config) == Vec2f{16.f, 490.f}); // 516 - 4 - 22
        CHECK(PlayerHudRenderer::noticePosition(hud, 0.5f, config) ==
              Vec2f{16.f, 490.f - PlayerHudRenderer::kNoticeRise / 2.f});
        CHECK(PlayerHudRenderer::noticePosition(hud, 1.f, config) ==
              Vec2f{16.f, 490.f - PlayerHudRenderer::kNoticeRise});

        CHECK(PlayerHudRenderer::noticeColor(0.f) == Color{255, 215, 64, 255});
        CHECK(PlayerHudRenderer::noticeColor(0.5f) == Color{255, 215, 64, 255});
        CHECK(PlayerHudRenderer::noticeColor(0.75f).a == 127);
        CHECK(PlayerHudRenderer::noticeColor(1.f).a == 0);
    }

    TEST_CASE("the layout stacks the exp bar, the HP bar and the text up from the bottom left margins")
    {
        const PlayerHudConfig config; // margin 16, 16; text 22; gap 4; HP bar 160 x 6; exp bar 160 x 4; border 1
        const PlayerHudRenderer::HudLayout hud = PlayerHudRenderer::layout({1024.f, 576.f}, 0.25f, 0.5f, config);
        CHECK(hud.exp.border == FloatRect{{16.f, 554.f}, {162.f, 6.f}}); // ends 16 above the bottom
        CHECK(hud.exp.background == FloatRect{{17.f, 555.f}, {160.f, 4.f}});
        CHECK(hud.exp.fill == FloatRect{{17.f, 555.f}, {80.f, 4.f}});
        CHECK(hud.hp.border == FloatRect{{16.f, 542.f}, {162.f, 8.f}}); // ends 4 above the exp bar's
        CHECK(hud.hp.background == FloatRect{{17.f, 543.f}, {160.f, 6.f}});
        CHECK(hud.hp.fill == FloatRect{{17.f, 543.f}, {40.f, 6.f}});
        CHECK(hud.text == Vec2f{16.f, 516.f}); // 542 - 4 - 22

        const PlayerHudRenderer::HudLayout over = PlayerHudRenderer::layout({1024.f, 576.f}, 2.f, 2.f, config);
        CHECK(over.hp.fill.size.x == 160.f);
        CHECK(over.exp.fill.size.x == 160.f);
        const PlayerHudRenderer::HudLayout under = PlayerHudRenderer::layout({1024.f, 576.f}, -1.f, -1.f, config);
        CHECK(under.hp.fill.size.x == 0.f);
        CHECK(under.exp.fill.size.x == 0.f);
    }

    TEST_CASE("the team's count is right of the bars, level with their bottom")
    {
        CHECK(PlayerHudRenderer::teamText(2, 3) == "Team 2/3");
        const PlayerHudConfig config; // 16 px margins, bars 160 wide with an outline of 1, text 22
        CHECK(PlayerHudRenderer::teamPosition({1024.f, 576.f}, config) ==
              Vec2f{16.f + 160.f + 2.f + PlayerHudRenderer::kTeamGap, 538.f});
    }

    TEST_CASE("submit draws both bars in screen space for a creature, and nothing for an entity without one")
    {
        HudFixture f;
        f.draw(); // no creature
        CHECK(f.rects.empty());

        const int exp = 125 + 91 / 2; // bulbasaur is mediumFast: 125 at 5, 216 at 6
        f.registry.add<CreatureComponent>(f.player, f.assets->handle<Species>("bulbasaur"), 5);
        f.registry.add<ExperienceComponent>(f.player, exp);
        f.registry.add<HealthComponent>(f.player, 15, 20);
        f.draw();
        const PlayerHudRenderer::HudLayout hud = PlayerHudRenderer::layout(
            {1024.f, 576.f}, 0.75f, PlayerHudRenderer::expFraction(Growth::MediumFast, 5, exp), f.config);
        REQUIRE(f.rects.size() == 6); // each: outline, background, fill, in that order
        CHECK(f.rects[0].rect == hud.hp.border);
        CHECK(f.rects[0].color == f.config.borderColor);
        CHECK(f.rects[1].rect == hud.hp.background);
        CHECK(f.rects[1].color == f.config.background);
        CHECK(f.rects[2].rect == hud.hp.fill);
        CHECK(f.rects[2].color == f.healthBar.high);
        CHECK(f.rects[3].rect == hud.exp.border);
        CHECK(f.rects[3].color == f.config.borderColor);
        CHECK(f.rects[4].rect == hud.exp.background);
        CHECK(f.rects[4].color == f.config.background);
        CHECK(f.rects[5].rect == hud.exp.fill);
        CHECK(f.rects[5].color == f.config.fill);
        for (const DrawnRect &rect : f.rects)
            CHECK(rect.screenSpace);
        CHECK(f.texts == 0); // no font: no text

        f.registry.destroy(f.player);
        f.draw(); // a dead id
        CHECK(f.rects.empty());
    }

    TEST_CASE("the HP bar shows the real HP at once, in the health bars' colours, and no fill at 0 (D134)")
    {
        HudFixture f;
        f.config.border = 0.f; // no outlines: each bar is its background, then its fill
        f.registry.add<CreatureComponent>(f.player, f.assets->handle<Species>("bulbasaur"), 5); // no exp: that bar is empty
        auto &health = f.registry.add<HealthComponent>(f.player, 20, 20);

        struct Case
        {
            int hp;
            float width;
            Color color;
        };
        const std::vector<Case> cases{{20, 160.f, f.healthBar.high},
                                      {10, 80.f, f.healthBar.mid}, // at half, not above it
                                      {4, 32.f, f.healthBar.low}};
        for (const Case &c : cases)
        {
            CAPTURE(c.hp);
            health.currentHP = c.hp;
            f.draw();
            REQUIRE(f.rects.size() == 3); // the HP bar's two, the exp bar's background
            CHECK(f.rects[1].rect.size.x == doctest::Approx(c.width));
            CHECK(f.rects[1].color == c.color);
        }

        health.currentHP = 0;
        f.draw();
        CHECK(f.rects.size() == 2); // both backgrounds

        f.registry.remove<HealthComponent>(f.player);
        f.draw();
        CHECK(f.rects.size() == 2);
    }
}

} // namespace pokemon_rpg
