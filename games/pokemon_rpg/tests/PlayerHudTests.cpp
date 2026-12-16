// Tests for PlayerHudRenderer (pokemon_rpg/state/PlayerHudRenderer.h, E06): the
// player's name, level and exp bar at the bottom left of the screen.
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
#include "pokemon_rpg/state/PlayerHudRenderer.h"

namespace pokemon_rpg
{
using engine::AssetDatabase;
using engine::AssetHandle;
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
        void drawText(const ResolvedText &) override { ++texts_; }
        Vec2f viewportSize() const override { return {1024.f, 576.f}; }
        void present() override {}
        bool isOpen() const override { return true; }
        std::optional<WindowEvent> pollEvent() override { return std::nullopt; }

    private:
        std::vector<DrawnRect> &rects_; // the test's, declared before the RenderSystem
        int &texts_;                    // likewise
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
        const PlayerHudRenderer::HudLayout hud = PlayerHudRenderer::layout({1024.f, 576.f}, 0.f, config);
        REQUIRE(hud.text == Vec2f{16.f, 528.f});
        CHECK(PlayerHudRenderer::noticePosition(hud, 0.f, config) == Vec2f{16.f, 502.f}); // 528 - 4 - 22
        CHECK(PlayerHudRenderer::noticePosition(hud, 0.5f, config) ==
              Vec2f{16.f, 502.f - PlayerHudRenderer::kNoticeRise / 2.f});
        CHECK(PlayerHudRenderer::noticePosition(hud, 1.f, config) ==
              Vec2f{16.f, 502.f - PlayerHudRenderer::kNoticeRise});

        CHECK(PlayerHudRenderer::noticeColor(0.f) == Color{255, 215, 64, 255});
        CHECK(PlayerHudRenderer::noticeColor(0.5f) == Color{255, 215, 64, 255});
        CHECK(PlayerHudRenderer::noticeColor(0.75f).a == 127);
        CHECK(PlayerHudRenderer::noticeColor(1.f).a == 0);
    }

    TEST_CASE("the layout puts the bar's outline at the margins from the bottom left, the text above it")
    {
        const PlayerHudConfig config; // margin 16, 16; text 22; gap 4; bar 160 x 4; border 1
        const PlayerHudRenderer::HudLayout hud = PlayerHudRenderer::layout({1024.f, 576.f}, 0.5f, config);
        CHECK(hud.border.position == Vec2f{16.f, 554.f});
        CHECK(hud.border.size == Vec2f{162.f, 6.f});
        CHECK(hud.background.position == Vec2f{17.f, 555.f});
        CHECK(hud.background.size == Vec2f{160.f, 4.f});
        CHECK(hud.fill.position == Vec2f{17.f, 555.f});
        CHECK(hud.fill.size == Vec2f{80.f, 4.f});
        CHECK(hud.text == Vec2f{16.f, 528.f});

        CHECK(PlayerHudRenderer::layout({1024.f, 576.f}, 2.f, config).fill.size.x == 160.f);
        CHECK(PlayerHudRenderer::layout({1024.f, 576.f}, -1.f, config).fill.size.x == 0.f);
    }

    TEST_CASE("submit draws the bar in screen space for a creature, and nothing for an entity without one")
    {
        std::vector<DrawnRect> rects;
        int texts = 0;
        FileSystemAssetResolver resolver("");
        ResourceCache resources(resolver);
        RenderSystem renderSystem(std::make_unique<HudRecorder>(rects, texts), resources, 16);
        const std::unique_ptr<AssetDatabase> assets = TestAssets::makeAssets({"creatures"});
        PlayerHudConfig config;
        config.borderColor = Color{1, 1, 1, 255};
        config.background = Color{2, 2, 2, 255};
        config.fill = Color{3, 3, 3, 255};

        Registry registry;
        const EntityID player = registry.create();
        auto draw = [&]
        {
            rects.clear();
            texts = 0;
            renderSystem.beginFrame();
            PlayerHudRenderer::submit(renderSystem, registry, *assets, player, FontHandle{}, config);
            renderSystem.endFrame();
        };

        draw(); // no creature
        CHECK(rects.empty());

        const AssetHandle<Species> bulbasaur = assets->handle<Species>("bulbasaur"); // mediumFast: 125 at 5, 216 at 6
        registry.add<CreatureComponent>(player, bulbasaur, 5);
        registry.add<ExperienceComponent>(player, 125 + 91 / 2);
        draw();
        const float fraction = PlayerHudRenderer::expFraction(Growth::MediumFast, 5, 125 + 91 / 2);
        const PlayerHudRenderer::HudLayout hud = PlayerHudRenderer::layout({1024.f, 576.f}, fraction, config);
        REQUIRE(rects.size() == 3); // outline, background, fill, in that order
        CHECK(rects[0].rect == hud.border);
        CHECK(rects[0].color == config.borderColor);
        CHECK(rects[1].rect == hud.background);
        CHECK(rects[1].color == config.background);
        CHECK(rects[2].rect == hud.fill);
        CHECK(rects[2].color == config.fill);
        for (const DrawnRect &rect : rects)
            CHECK(rect.screenSpace);
        CHECK(texts == 0); // no font: no text

        registry.destroy(player);
        draw(); // a dead id
        CHECK(rects.empty());
    }
}

} // namespace pokemon_rpg
