// Tests for the battle area (group_battle G08): BattleArea
// (pokemon_rpg/domain/battle/BattleArea.h) and how BattleAreaRenderer
// (pokemon_rpg/state/BattleAreaRenderer.h) draws it. Where a battle's area is:
// BattleDirectorTests; its place in a frame: GameplayRendererTests.
#include <doctest/doctest.h>

#include <cmath>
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

    // The rings in the order drawn; a rect is recorded as a ring without a size.
    class RingRecorder : public IRenderer
    {
    public:
        explicit RingRecorder(std::vector<RingDraw> &rings) : rings_(rings) {}

        void clear() override {}
        void beginWorldView(const CameraView &) override {}
        void setDefaultView() override {}
        void drawSprite(const SpriteDraw &) override {}
        void drawDebugRect(float, float, float, float) override {}
        void drawRect(float, float, float, float, Color color, bool) override
        {
            rings_.push_back(RingDraw{{}, 0.f, 0.f, color});
        }
        void drawRing(const RingDraw &ring) override { rings_.push_back(ring); }
        void drawText(const ResolvedText &) override {}
        Vec2f viewportSize() const override { return {1024.f, 576.f}; }
        void present() override {}
        bool isOpen() const override { return true; }
        std::optional<WindowEvent> pollEvent() override { return std::nullopt; }

    private:
        std::vector<RingDraw> &rings_; // the fixture's, declared before the RenderSystem
    };

    struct AreaFixture
    {
        std::vector<RingDraw> rings; // by the last draw()
        FileSystemAssetResolver resolver{""};
        ResourceCache resources{resolver};
        RenderSystem renderSystem{std::make_unique<RingRecorder>(rings), resources, 16};
        BattleArea area{{500.f, 400.f}, 280.f};
        CameraView view{500.f, 400.f, 1024.f, 576.f};
        BattleAreaConfig config;

        // Between two rects at depth 0: one on the ground, one among the effects.
        void draw()
        {
            rings.clear();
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
    TEST_CASE("contains: the centre and the edge are inside, beyond it is not")
    {
        const BattleArea area{{100.f, 50.f}, 5.f};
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
            const float radius = BattleAreaRenderer::coveringRadius(BattleArea{center, 280.f}, view);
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
}

} // namespace pokemon_rpg
