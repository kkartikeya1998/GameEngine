// Tests for OpponentListRenderer (pokemon_rpg/state/OpponentListRenderer.h,
// group_battle G07): the running battle's opponents at the bottom right of the
// screen. Fixtures: fixtures/creatures/ (bulbasaur, charmander).
#include <doctest/doctest.h>

#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string>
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
#include "pokemon_rpg/domain/battle/BattleDirector.h"
#include "pokemon_rpg/ecs/battle/CreatureComponent.h"
#include "pokemon_rpg/ecs/health/HealthComponent.h"
#include "pokemon_rpg/state/OpponentListRenderer.h"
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
    constexpr Vec2f kViewport{1024.f, 576.f};

    struct DrawnList
    {
        struct Rect
        {
            FloatRect rect;
            Color color;
        };
        std::vector<Rect> rects; // the screen-space ones
        std::vector<ResolvedText> texts;
        int worldRects = 0;
    };

    class ListRecorder : public IRenderer
    {
    public:
        explicit ListRecorder(DrawnList &drawn) : drawn_(drawn) {}

        void clear() override {}
        void beginWorldView(const CameraView &) override {}
        void setDefaultView() override {}
        void drawSprite(const SpriteDraw &) override {}
        void drawDebugRect(float, float, float, float) override {}
        void drawRect(float x, float y, float w, float h, Color color, bool screenSpace) override
        {
            if (screenSpace)
                drawn_.rects.push_back({FloatRect{{x, y}, {w, h}}, color});
            else
                ++drawn_.worldRects;
        }
        void drawRing(const engine::RingDraw &) override {}
        void drawText(const ResolvedText &text) override { drawn_.texts.push_back(text); }
        Vec2f viewportSize() const override { return kViewport; }
        void present() override {}
        bool isOpen() const override { return true; }
        std::optional<WindowEvent> pollEvent() override { return std::nullopt; }

    private:
        DrawnList &drawn_; // the test's, declared before the RenderSystem
    };

    struct ListFixture
    {
        DrawnList drawn; // by the last draw()
        FileSystemAssetResolver resolver{""};
        ResourceCache resources{resolver};
        RenderSystem renderSystem{std::make_unique<ListRecorder>(drawn), resources, 16};
        std::unique_ptr<AssetDatabase> assets = TestAssets::makeAssets({"creatures"});
        GameConfig config;
        Registry registry;

        EntityID creature(const char *species, int level, int hp, int maxHP)
        {
            const EntityID id = registry.create();
            registry.add<CreatureComponent>(id, assets->handle<Species>(species), level);
            registry.add<HealthComponent>(id, hp, maxHP);
            return id;
        }

        // With a valid font unless told otherwise; the recorder never looks it up.
        void draw(const std::vector<Opponent> &opponents, FontHandle font = FontHandle{1})
        {
            drawn = DrawnList{};
            renderSystem.beginFrame();
            OpponentListRenderer::submit(renderSystem, registry, *assets, opponents, font, config);
            renderSystem.endFrame();
        }
    };
}

TEST_SUITE("OpponentList")
{
    TEST_CASE("one entry: the bar's outline ends at the margins from the bottom right, the text above it")
    {
        const OpponentListConfig config; // margin 16, 16; text 18; gap 3; bar 180 x 4
        const std::vector<float> half{0.5f};
        const auto entries = OpponentListRenderer::layout(kViewport, half, 1.f, config);
        REQUIRE(entries.size() == 1);
        CHECK(entries[0].bar.border == FloatRect{{826.f, 554.f}, {182.f, 6.f}}); // to 1008 and 560
        CHECK(entries[0].bar.background == FloatRect{{827.f, 555.f}, {180.f, 4.f}});
        CHECK(entries[0].bar.fill == FloatRect{{827.f, 555.f}, {90.f, 4.f}});
        CHECK(entries[0].text == Vec2f{826.f, 533.f}); // 554 - 3 - 18
        CHECK(OpponentListRenderer::layout(kViewport, {}, 1.f, config).empty());
    }

    TEST_CASE("five entries stack up inside the screen without overlapping, and stay put when the first one leaves")
    {
        const OpponentListConfig config;
        const std::vector<float> five{1.f, 0.8f, 0.6f, 0.4f, 0.2f};
        const auto entries = OpponentListRenderer::layout(kViewport, five, 1.f, config);
        REQUIRE(entries.size() == 5);
        CHECK(entries[0].text.y >= 0.f);
        for (std::size_t i = 0; i < entries.size(); ++i)
        {
            CAPTURE(i);
            CHECK(entries[i].text.x == entries[0].text.x);
            CHECK(entries[i].bar.fill.size.x == doctest::Approx(five[i] * config.barWidth));
            const float bottom = entries[i].bar.border.position.y + entries[i].bar.border.size.y;
            if (i + 1 < entries.size())
                CHECK(entries[i + 1].text.y == bottom + config.entryGap);
            else
                CHECK(bottom == kViewport.y - config.marginY);
        }

        const auto four = OpponentListRenderer::layout(kViewport, std::span(five).subspan(1), 1.f, config);
        REQUIRE(four.size() == 4);
        for (std::size_t i = 0; i < four.size(); ++i)
        {
            CAPTURE(i);
            CHECK(four[i].text == entries[i + 1].text);
            CHECK(four[i].bar.border == entries[i + 1].bar.border);
        }
    }

    TEST_CASE("faded scales the opacity alone")
    {
        CHECK(OpponentListRenderer::faded(Color{10, 20, 30, 200}, 0.5f) == Color{10, 20, 30, 100});
        CHECK(OpponentListRenderer::faded(Color{10, 20, 30, 200}, 1.f) == Color{10, 20, 30, 200});
    }

    TEST_CASE("every opponent has its name, level and real HP in joining order, the waiting ones dimmed (D134)")
    {
        ListFixture f;
        f.config.opponentList.waitingAlpha = 0.5f;
        const std::vector<Opponent> opponents{{f.creature("charmander", 3, 19, 19), true},
                                              {f.creature("bulbasaur", 7, 5, 20), true},
                                              {f.creature("charmander", 4, 1, 10), false}};
        f.draw(opponents);

        REQUIRE(f.drawn.texts.size() == 3);
        const std::string charmander = f.assets->find<Species>("charmander")->name;
        const std::string bulbasaur = f.assets->find<Species>("bulbasaur")->name;
        CHECK(f.drawn.texts[0].text == PlayerHudRenderer::label(charmander, 3));
        CHECK(f.drawn.texts[1].text == PlayerHudRenderer::label(bulbasaur, 7));
        CHECK(f.drawn.texts[2].text == PlayerHudRenderer::label(charmander, 4));
        CHECK(f.drawn.texts[0].position.y < f.drawn.texts[1].position.y);
        CHECK(f.drawn.texts[1].position.y < f.drawn.texts[2].position.y);

        const std::vector<float> fractions{1.f, 0.25f, 0.1f};
        const auto places =
            OpponentListRenderer::layout(kViewport, fractions, f.config.playerHud.border, f.config.opponentList);
        const HealthBarConfig &bars = f.config.battle.healthBar;
        const std::vector<Color> fills{bars.high, bars.mid, bars.low};
        REQUIRE(f.drawn.rects.size() == 9); // each: outline, background, fill
        for (std::size_t i = 0; i < opponents.size(); ++i)
        {
            CAPTURE(i);
            const float alpha = opponents[i].fighting ? 1.f : 0.5f;
            const DrawnList::Rect *rect = &f.drawn.rects[i * 3];
            CHECK(rect[0].rect == places[i].bar.border);
            CHECK(rect[0].color == OpponentListRenderer::faded(f.config.playerHud.borderColor, alpha));
            CHECK(rect[1].rect == places[i].bar.background);
            CHECK(rect[1].color == OpponentListRenderer::faded(f.config.playerHud.background, alpha));
            CHECK(rect[2].rect == places[i].bar.fill);
            CHECK(rect[2].color == OpponentListRenderer::faded(fills[i], alpha));
            CHECK(f.drawn.texts[i].position == places[i].text);
            CHECK(f.drawn.texts[i].characterSize == f.config.opponentList.textSize);
            CHECK(f.drawn.texts[i].color == OpponentListRenderer::faded(f.config.playerHud.text, alpha));
        }
        CHECK(f.drawn.worldRects == 0);
    }

    TEST_CASE("nothing without a battle, only the bars without a font, and no entry for an opponent that is gone")
    {
        ListFixture f;
        f.draw({});
        CHECK(f.drawn.rects.empty());
        CHECK(f.drawn.texts.empty());

        const EntityID left = f.creature("charmander", 3, 19, 19);
        const EntityID gone = f.creature("bulbasaur", 3, 19, 19);
        f.draw({Opponent{left, true}}, FontHandle{});
        CHECK(f.drawn.rects.size() == 3);
        CHECK(f.drawn.texts.empty());

        f.registry.destroy(gone);
        f.draw({Opponent{gone, true}, Opponent{left, true}});
        CHECK(f.drawn.rects.size() == 3);
        CHECK(f.drawn.texts.size() == 1);
        f.draw({Opponent{gone, true}});
        CHECK(f.drawn.rects.empty());
    }
}

} // namespace pokemon_rpg
