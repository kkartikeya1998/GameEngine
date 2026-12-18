// Tests for the battle area (group_battle G08): BattleArea
// (pokemon_rpg/domain/battle/BattleArea.h) and how BattleAreaRenderer
// (pokemon_rpg/state/BattleAreaRenderer.h) draws it. Where a battle's area is:
// BattleDirectorTests; its place in a frame: GameplayRendererTests.
#include <doctest/doctest.h>

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "pokemon_rpg/ecs/battle/WaveComponent.h"
#include "pokemon_rpg/state/WaveRenderer.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "engine/assets/FileSystemAssetResolver.h"
#include "engine/render/IRenderer.h"
#include "engine/render/RenderSystem.h"
#include "engine/resources/ResourceCache.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/domain/battle/BattleArea.h"
#include "pokemon_rpg/state/BattleAreaRenderer.h"

namespace pokemon_rpg
{
using engine::CameraView;
using engine::Color;
using engine::FileSystemAssetResolver;
using engine::FloatRect;
using engine::IRenderer;
using engine::RenderLayer;
using engine::RenderSystem;
using engine::ResolvedText;
using engine::ResourceCache;
using engine::RingDraw;
using engine::SpriteDraw;
using engine::Vec2f;
using engine::WindowEvent;

namespace
{
    constexpr Color kMarker{9, 9, 9, 255};

    struct Drawn
    {
        struct Rect
        {
            FloatRect rect;
            Color color;
        };
        std::vector<RingDraw> rings; // in order, each marker as one without a size
        std::vector<Rect> rects;     // in order, the markers too
    };

    float areaOf(const FloatRect &r) { return r.size.x * r.size.y; }

    class RingRecorder : public IRenderer
    {
    public:
        explicit RingRecorder(Drawn &drawn) : drawn_(drawn) {}

        void clear() override {}
        void beginWorldView(const CameraView &) override {}
        void setDefaultView() override {}
        void drawSprite(const SpriteDraw &) override {}
        void drawDebugRect(float, float, float, float) override {}
        void drawRect(float x, float y, float w, float h, Color color, bool) override
        {
            drawn_.rects.push_back({FloatRect{{x, y}, {w, h}}, color});
            if (color == kMarker)
                drawn_.rings.push_back(RingDraw{{}, 0.f, 0.f, color});
        }
        void drawRing(const RingDraw &ring) override { drawn_.rings.push_back(ring); }
        void drawText(const ResolvedText &) override {}
        Vec2f viewportSize() const override { return {1024.f, 576.f}; }
        void present() override {}
        bool isOpen() const override { return true; }
        std::optional<WindowEvent> pollEvent() override { return std::nullopt; }

    private:
        Drawn &drawn_; // the fixture's, declared before the RenderSystem
    };

    struct AreaFixture
    {
        Drawn drawn; // by the last draw()
        std::vector<RingDraw> &rings = drawn.rings;
        FileSystemAssetResolver resolver{""};
        ResourceCache resources{resolver};
        RenderSystem renderSystem{std::make_unique<RingRecorder>(drawn), resources, 16};
        BattleArea area = BattleArea::circle({500.f, 400.f}, 280.f);
        CameraView view{500.f, 400.f, 1024.f, 576.f};
        BattleAreaConfig config;

        // Between two rects at depth 0: one on the ground, one among the effects.
        void draw()
        {
            drawn.rings.clear();
            drawn.rects.clear();
            renderSystem.beginFrame();
            renderSystem.submitRect(RenderLayer::GroundDecoration, 0.f, 0.f, 0.f, 1.f, 1.f, kMarker);
            renderSystem.submitRect(RenderLayer::ForegroundEffects, 0.f, 0.f, 0.f, 1.f, 1.f, kMarker);
            BattleAreaRenderer::submit(renderSystem, area, view, config);
            renderSystem.endFrame();
        }
    };
}

TEST_SUITE("BattleArea")
{
    TEST_CASE("a wave's hit square is outlined with the area's line, with art or without")
    {
        AreaFixture f;
        f.config.lineWidth = 3.f;
        f.config.line = Color{9, 8, 7, 200};
        engine::Registry registry;
        const engine::EntityID id = registry.create();
        registry.add<engine::PositionComponent>(id, 500.f, 400.f);
        WaveComponent &wave = registry.add<WaveComponent>(id);
        wave.shape = WaveShape{240.f, 600.f, 96.f, 16.f};
        wave.z = 10.f;
        const auto draw = [&]
        {
            f.drawn.rects.clear();
            f.renderSystem.beginFrame();
            WaveRenderer::submit(f.renderSystem, registry, f.config);
            f.renderSystem.endFrame();
        };

        draw();
        CHECK(f.drawn.rects.size() == 5); // the edge, then the square that stands for the art
        registry.add<engine::SpriteAssetComponent>(id);
        draw();
        REQUIRE(f.drawn.rects.size() == 4);
        const FloatRect square{{452.f, 342.f}, {96.f, 96.f}}; // raised by its z
        CHECK(f.drawn.rects[0].rect == FloatRect{square.position, {96.f, 3.f}});
        float covered = 0.f;
        for (const auto &side : f.drawn.rects)
        {
            CHECK(side.color == f.config.line);
            covered += areaOf(side.rect);
        }
        CHECK(covered == doctest::Approx(96.f * 96.f - 90.f * 90.f));

        f.config.line.a = 0; // not drawn
        draw();
        CHECK(f.drawn.rects.empty());
    }

    TEST_CASE("contains: the centre and the edge are inside, beyond it is not")
    {
        const BattleArea area = BattleArea::circle({100.f, 50.f}, 5.f);
        CHECK(area.contains({100.f, 50.f}));
        CHECK(area.contains({105.f, 50.f}));
        CHECK(area.contains({103.f, 46.f})); // 3, 4: 5 away
        CHECK_FALSE(area.contains({105.1f, 50.f}));
        CHECK_FALSE(area.contains({104.f, 54.f})); // inside the box around it, not the circle
    }

    TEST_CASE("the built-in look is the line alone, along the inside of the edge, under what lies on the ground")
    {
        AreaFixture f;
        f.draw();
        REQUIRE(f.rings.size() == 3);
        CHECK(f.rings[0].center == f.area.center);
        CHECK(f.rings[0].outerRadius == 280.f);
        CHECK(f.rings[0].innerRadius == 280.f - f.config.lineWidth);
        CHECK(f.rings[0].color == f.config.line);
        CHECK(f.rings[1].color == kMarker);
        CHECK(f.rings[2].color == kMarker);
    }

    TEST_CASE("with every colour: the fill, then the line, and the outside just under the effects")
    {
        AreaFixture f;
        f.config.fill = Color{1, 0, 0, 40};
        f.config.line = Color{0, 1, 0, 255};
        f.config.outside = Color{0, 0, 1, 150};
        f.draw();
        REQUIRE(f.rings.size() == 5);
        CHECK(f.rings[0].color == f.config.fill);
        CHECK(f.rings[0].innerRadius == 0.f);
        CHECK(f.rings[0].outerRadius == 280.f);
        CHECK(f.rings[1].color == f.config.line);
        CHECK(f.rings[2].color == kMarker); // the ground's
        CHECK(f.rings[3].color == f.config.outside);
        CHECK(f.rings[3].innerRadius == 280.f); // from the edge on
        CHECK(f.rings[3].outerRadius == BattleAreaRenderer::coveringRadius(f.area, f.view));
        CHECK(f.rings[4].color == kMarker); // the effects'
    }

    TEST_CASE("the outside reaches every corner of the view, also from a centre off the view's")
    {
        const CameraView view{500.f, 400.f, 1024.f, 576.f};
        for (const Vec2f center : {Vec2f{500.f, 400.f}, Vec2f{100.f, 380.f}, Vec2f{900.f, 650.f}})
        {
            const float radius = BattleAreaRenderer::coveringRadius(BattleArea::circle(center, 280.f), view);
            for (const float x : {-12.f, 1012.f})
                for (const float y : {112.f, 688.f})
                    CHECK(std::hypot(x - center.x, y - center.y) < radius);
        }
    }

    TEST_CASE("without a camera there is no outside to draw, and a line wider than the circle fills it")
    {
        AreaFixture f;
        f.view = CameraView{};
        f.config.outside = Color{0, 0, 1, 150};
        f.config.lineWidth = 1000.f;
        f.draw();
        REQUIRE(f.rings.size() == 3);
        CHECK(f.rings[0].color == f.config.line);
        CHECK(f.rings[0].innerRadius == 0.f);
    }

    TEST_CASE("a rectangle contains its edges and corners, and nothing beyond (D141)")
    {
        const FloatRect box{{100.f, 50.f}, {40.f, 20.f}};
        const BattleArea area = BattleArea::rectangle(box);
        CHECK(area.center == Vec2f{120.f, 60.f});
        CHECK(area.bounds() == box);
        CHECK(area.contains({120.f, 60.f}));
        CHECK(area.contains({100.f, 50.f}));
        CHECK(area.contains({140.f, 70.f}));
        CHECK_FALSE(area.contains({140.5f, 60.f}));
        CHECK_FALSE(area.contains({120.f, 49.5f}));
    }

    TEST_CASE("a box is inside a rectangle up to its edge, and overlaps it once any of it is in (D149)")
    {
        const BattleArea area = BattleArea::rectangle({{100.f, 50.f}, {40.f, 20.f}});
        CHECK(area.containsBox({100.f, 50.f, 10.f, 10.f})); // in the corner
        CHECK(area.containsBox({100.f, 50.f, 40.f, 20.f})); // the whole of it
        CHECK_FALSE(area.containsBox({99.5f, 55.f, 10.f, 10.f}));
        CHECK_FALSE(area.containsBox({110.f, 61.f, 10.f, 10.f}));
        CHECK_FALSE(area.containsBox({90.f, 40.f, 60.f, 40.f})); // all round it

        CHECK(area.overlapsBox({110.f, 55.f, 10.f, 10.f}));
        CHECK(area.overlapsBox({90.5f, 55.f, 10.f, 10.f}));
        CHECK(area.overlapsBox({90.f, 40.f, 60.f, 40.f}));
        CHECK_FALSE(area.overlapsBox({90.f, 55.f, 10.f, 10.f})); // touches it
        CHECK_FALSE(area.overlapsBox({110.f, 70.f, 10.f, 10.f}));
        CHECK_FALSE(area.overlapsBox({200.f, 55.f, 10.f, 10.f}));
    }

    TEST_CASE("a box against a circle: its corners decide whether it is inside, its nearest point whether it overlaps")
    {
        const BattleArea area = BattleArea::circle({100.f, 100.f}, 50.f);
        CHECK(area.containsBox({100.f, 100.f, 30.f, 40.f}));       // its far corner is 30, 40: 50 away
        CHECK_FALSE(area.containsBox({100.f, 100.f, 31.f, 40.f})); // in the box around the circle all the same
        CHECK(area.overlapsBox({80.f, 80.f, 10.f, 10.f}));
        CHECK(area.overlapsBox({149.f, 90.f, 10.f, 20.f}));
        CHECK_FALSE(area.overlapsBox({150.f, 90.f, 10.f, 20.f})); // touches it
        CHECK_FALSE(area.overlapsBox({140.f, 140.f, 10.f, 10.f})); // beside the round corner
        CHECK(area.overlapsBox({0.f, 0.f, 200.f, 200.f}));         // all round it
    }

    TEST_CASE("frame: the four parts around the inner rect, without overlap, also when it reaches out or misses")
    {
        const FloatRect outer{{0.f, 0.f}, {100.f, 60.f}};
        const auto parts = BattleAreaRenderer::frame(outer, FloatRect{{20.f, 10.f}, {50.f, 30.f}});
        CHECK(parts[0] == FloatRect{{0.f, 0.f}, {100.f, 10.f}});
        CHECK(parts[1] == FloatRect{{0.f, 40.f}, {100.f, 20.f}});
        CHECK(parts[2] == FloatRect{{0.f, 10.f}, {20.f, 30.f}});
        CHECK(parts[3] == FloatRect{{70.f, 10.f}, {30.f, 30.f}});

        const auto covered = [&](const FloatRect &inner)
        {
            float sum = 0.f;
            const auto around = BattleAreaRenderer::frame(outer, inner);
            for (std::size_t i = 0; i < around.size(); ++i)
            {
                CHECK(around[i].size.x >= 0.f);
                CHECK(around[i].size.y >= 0.f);
                sum += areaOf(around[i]);
                for (std::size_t j = i + 1; j < around.size(); ++j)
                    if (areaOf(around[i]) > 0.f && areaOf(around[j]) > 0.f)
                        CHECK_FALSE(around[i].intersects(around[j]));
            }
            return sum;
        };
        CHECK(covered({{80.f, -10.f}, {50.f, 30.f}}) == 6000.f - 20.f * 20.f); // over the top right corner
        CHECK(covered({{200.f, 10.f}, {50.f, 30.f}}) == 6000.f);               // beside it
        CHECK(covered({{-10.f, -10.f}, {200.f, 200.f}}) == 0.f);               // all around it
    }

    TEST_CASE("a rectangular area is drawn with rects: fill and line on the ground, the outside up to the view's edge")
    {
        AreaFixture f;
        f.area = BattleArea::rectangle({{300.f, 250.f}, {400.f, 300.f}});
        f.config.lineWidth = 4.f;
        f.config.fill = Color{1, 0, 0, 40};
        f.config.line = Color{0, 1, 0, 100};
        f.config.outside = Color{0, 0, 1, 150};
        f.draw();
        CHECK(f.rings.size() == 2); // the markers
        REQUIRE(f.drawn.rects.size() == 11);
        CHECK(f.drawn.rects[0].color == f.config.fill);
        CHECK(f.drawn.rects[0].rect == f.area.bounds());
        float line = 0.f;
        float outside = 0.f;
        for (std::size_t i = 0; i < 4; ++i)
        {
            CHECK(f.drawn.rects[1 + i].color == f.config.line);
            CHECK(f.drawn.rects[6 + i].color == f.config.outside);
            line += areaOf(f.drawn.rects[1 + i].rect);
            outside += areaOf(f.drawn.rects[6 + i].rect);
        }
        CHECK(f.drawn.rects[5].color == kMarker);  // the ground's
        CHECK(f.drawn.rects[10].color == kMarker); // the effects'
        CHECK(line == 400.f * 300.f - 392.f * 292.f);
        CHECK(outside == 1024.f * 576.f - 400.f * 300.f);
    }

    TEST_CASE("a rectangular area with the built-in look is its line alone")
    {
        AreaFixture f;
        f.area = BattleArea::rectangle({{300.f, 250.f}, {400.f, 300.f}});
        f.draw();
        REQUIRE(f.drawn.rects.size() == 6);
        for (std::size_t i = 0; i < 4; ++i)
            CHECK(f.drawn.rects[i].color == f.config.line);
    }
}

} // namespace pokemon_rpg
