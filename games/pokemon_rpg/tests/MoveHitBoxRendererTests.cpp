// Tests for MoveHitBoxRenderer (pokemon_rpg/state/MoveHitBoxRenderer.h), the debug
// boxes of the moves, and for WaveRenderer, which draws a wave without art. That
// only a Debug build shows the boxes: GameplayRendererTests.
#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "engine/assets/FileSystemAssetResolver.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/render/IRenderer.h"
#include "engine/render/RenderSystem.h"
#include "engine/resources/ResourceCache.h"
#include "pokemon_rpg/ecs/actor/ActionComponent.h"
#include "pokemon_rpg/ecs/actor/ActorAction.h"
#include "pokemon_rpg/ecs/battle/BurstComponent.h"
#include "pokemon_rpg/ecs/battle/ConeComponent.h"
#include "pokemon_rpg/ecs/battle/ProjectileComponent.h"
#include "pokemon_rpg/ecs/battle/WaveComponent.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"
#include "pokemon_rpg/state/MoveHitBoxRenderer.h"
#include "pokemon_rpg/state/WaveRenderer.h"

namespace pokemon_rpg
{
using engine::CameraView;
using engine::CollisionComponent;
using engine::Color;
using engine::EntityID;
using engine::FileSystemAssetResolver;
using engine::FloatRect;
using engine::IRenderer;
using engine::PositionComponent;
using engine::Registry;
using engine::RenderSystem;
using engine::ResolvedText;
using engine::ResourceCache;
using engine::SpriteAssetComponent;
using engine::SpriteDraw;
using engine::Vec2f;
using engine::WindowEvent;
using engine::kUnbounded;

namespace
{
    struct Rect
    {
        FloatRect rect;
        Color color;
    };

    class RectRecorder : public IRenderer
    {
    public:
        explicit RectRecorder(std::vector<Rect> &rects) : rects_(rects) {}

        void clear() override {}
        void beginWorldView(const CameraView &) override {}
        void setDefaultView() override {}
        void drawSprite(const SpriteDraw &) override {}
        void drawDebugRect(float, float, float, float) override { FAIL("not an exact box"); }
        void drawRect(float x, float y, float w, float h, Color color, bool) override
        {
            rects_.push_back({FloatRect{{x, y}, {w, h}}, color});
        }
        void drawRing(const engine::RingDraw &) override {}
        void drawText(const ResolvedText &) override {}
        Vec2f viewportSize() const override { return {1024.f, 576.f}; }
        void present() override {}
        bool isOpen() const override { return true; }
        std::optional<WindowEvent> pollEvent() override { return std::nullopt; }

    private:
        std::vector<Rect> &rects_; // the fixture's, declared before the RenderSystem
    };

    struct Fixture
    {
        std::vector<Rect> rects;
        FileSystemAssetResolver resolver{""};
        ResourceCache resources{resolver};
        RenderSystem renderSystem{std::make_unique<RectRecorder>(rects), resources, 16};
        Registry registry;

        EntityID at(float x, float y)
        {
            const EntityID id = registry.create();
            registry.add<PositionComponent>(id, x, y);
            return id;
        }

        // The boxes drawn now: what each four sides in a row go around.
        std::vector<FloatRect> boxes()
        {
            rects.clear();
            renderSystem.beginFrame();
            MoveHitBoxRenderer::submit(renderSystem, registry);
            renderSystem.endFrame();

            std::vector<FloatRect> found;
            REQUIRE(rects.size() % 4 == 0);
            for (std::size_t i = 0; i < rects.size(); i += 4)
            {
                Vec2f low = rects[i].rect.position;
                Vec2f high = low;
                float covered = 0.f;
                for (std::size_t side = i; side < i + 4; ++side)
                {
                    const FloatRect &r = rects[side].rect;
                    CHECK(rects[side].color == MoveHitBoxRenderer::kColor);
                    low = {std::min(low.x, r.position.x), std::min(low.y, r.position.y)};
                    high = {std::max(high.x, r.position.x + r.size.x), std::max(high.y, r.position.y + r.size.y)};
                    covered += r.size.x * r.size.y;
                }
                const Vec2f size = high - low;
                const float line = 2.f * MoveHitBoxRenderer::kLine;
                CHECK(covered == doctest::Approx(size.x * size.y - (size.x - line) * (size.y - line))); // a line only
                found.push_back(FloatRect{low, size});
            }
            return found;
        }

        // The box around the middles of the dots drawn now.
        FloatRect dotted()
        {
            rects.clear();
            renderSystem.beginFrame();
            MoveHitBoxRenderer::submit(renderSystem, registry);
            renderSystem.endFrame();
            if (rects.empty())
                return {};
            constexpr float half = MoveHitBoxRenderer::kLine / 2.f;
            Vec2f low = rects[0].rect.position + Vec2f{half, half};
            Vec2f high = low;
            for (const Rect &dot : rects)
            {
                CHECK(dot.color == MoveHitBoxRenderer::kColor);
                CHECK(dot.rect.size == Vec2f{2.f * half, 2.f * half});
                const Vec2f at = dot.rect.position + Vec2f{half, half};
                low = {std::min(low.x, at.x), std::min(low.y, at.y)};
                high = {std::max(high.x, at.x), std::max(high.y, at.y)};
            }
            return FloatRect{low, high - low};
        }
    };
}

TEST_SUITE("MoveHitBoxRenderer")
{
    TEST_CASE("a wave's footprint is dotted at its z and at the top of its height, turned to its way, with art or without")
    {
        Fixture f;
        const EntityID id = f.at(500.f, 400.f);
        WaveComponent &wave = f.registry.add<WaveComponent>(id);
        wave.shape = WaveShape{240.f, 600.f, 96.f, 20.f, 16.f};
        wave.z = 10.f;
        wave.dir = {1.f, 0.f};
        CHECK(f.dotted() == FloatRect{{490.f, 326.f}, {20.f, 96.f + 16.f}});
        f.registry.add<SpriteAssetComponent>(id);
        CHECK(f.dotted() == FloatRect{{490.f, 326.f}, {20.f, 96.f + 16.f}});
        wave.dir = {0.f, 1.f};
        CHECK(f.dotted() == FloatRect{{452.f, 364.f}, {96.f, 20.f + 16.f}});
        wave.dir = {0.6f, 0.8f};
        const FloatRect slanting = f.dotted();
        CHECK(slanting.size.x == doctest::Approx(0.6f * 20.f + 0.8f * 96.f));
        CHECK(slanting.size.y == doctest::Approx(0.8f * 20.f + 0.6f * 96.f + 16.f));
    }

    TEST_CASE("a projectile's cube is outlined at its bottom and its top, half its size below and above its z")
    {
        Fixture f;
        ProjectileComponent &projectile = f.registry.add<ProjectileComponent>(f.at(500.f, 400.f));
        projectile.shape = ProjectileShape{600.f, 900.f, 32.f, 32.f};
        projectile.z = 40.f;
        CHECK(f.boxes() ==
              std::vector<FloatRect>{{{484.f, 360.f}, {32.f, 32.f}}, {{484.f, 328.f}, {32.f, 32.f}}});
    }

    TEST_CASE("a dash shows its user's footprint from its feet to its reach, on its way out only")
    {
        Fixture f;
        const EntityID user = f.at(500.f, 400.f);
        f.registry.add<CollisionComponent>(user, 0.f, 0.f, 20.f, 10.f);
        f.registry.add<ElevationComponent>(user).z = 6.f;
        f.registry.add<ActionComponent>(user);
        CHECK(f.boxes().empty());

        DashState dash;
        dash.reach = 30.f;
        dash.phase = DashPhase::Windup;
        REQUIRE(ActorAction::start(*f.registry.get<ActionComponent>(user), UsingMove{{}, "attack", dash}));
        const auto running = [&] { return ActorAction::motion<DashState>(f.registry.get<ActionComponent>(user)); };
        CHECK(f.boxes().empty());

        running()->phase = DashPhase::Out;
        CHECK(f.boxes() ==
              std::vector<FloatRect>{{{490.f, 384.f}, {20.f, 10.f}}, {{490.f, 354.f}, {20.f, 10.f}}});
        running()->reach = kUnbounded; // no top to show
        CHECK(f.boxes() == std::vector<FloatRect>{{{490.f, 384.f}, {20.f, 10.f}}});

        running()->phase = DashPhase::Back;
        CHECK(f.boxes().empty());
    }

    TEST_CASE("a burst is dotted around what it has grown to, at its z and its height - nothing in its delay")
    {
        Fixture f;
        BurstComponent &burst = f.registry.add<BurstComponent>(f.at(500.f, 400.f));
        burst.shape = BurstShape{{100.f, 40.f}, 16.f, 0.1f, 0.2f};
        burst.z = 10.f;
        CHECK(f.dotted() == FloatRect{});
        burst.age = 0.2f; // half of it
        const FloatRect drawn = f.dotted();
        CHECK(drawn.position.x == doctest::Approx(450.f).epsilon(0.002));
        CHECK(drawn.size.x == doctest::Approx(100.f).epsilon(0.01));
        CHECK(drawn.position.y == doctest::Approx(400.f - 20.f - 26.f).epsilon(0.002));
        CHECK(drawn.size.y == doctest::Approx(40.f + 16.f).epsilon(0.02));
    }

    TEST_CASE("a groundOnly burst is one ring, on the ground (D178)")
    {
        Fixture f;
        BurstComponent &burst = f.registry.add<BurstComponent>(f.at(500.f, 400.f));
        burst.shape = BurstShape{{100.f, 40.f}, 16.f, 0.f, 0.f};
        (void)f.dotted();
        const std::size_t both = f.rects.size();
        burst.shape.groundOnly = true;
        const FloatRect drawn = f.dotted();
        CHECK(f.rects.size() * 2 == both);
        CHECK(drawn.position.y == doctest::Approx(360.f).epsilon(0.002));
        CHECK(drawn.size.y == doctest::Approx(80.f).epsilon(0.02));
    }

    TEST_CASE("a cone is dotted around the triangle it has come out to, at its user's feet and its height")
    {
        Fixture f;
        ConeComponent &cone = f.registry.add<ConeComponent>(f.at(500.f, 400.f));
        cone.dir = {1.f, 0.f};
        cone.shape = ConeShape{200.f, 100.f, 1000.f, 1.f, 16.f};
        cone.z = 10.f;
        cone.age = 0.1f; // half of it
        const FloatRect drawn = f.dotted();
        CHECK(drawn.position.x == doctest::Approx(500.f));
        CHECK(drawn.size.x == doctest::Approx(100.f));
        CHECK(drawn.position.y == doctest::Approx(400.f - 25.f - 26.f));
        CHECK(drawn.size.y == doctest::Approx(50.f + 16.f));
    }

    TEST_CASE("WaveRenderer draws a box for a wave without art, and nothing for one with it")
    {
        Fixture f;
        const EntityID id = f.at(500.f, 400.f);
        WaveComponent &wave = f.registry.add<WaveComponent>(id);
        wave.shape = WaveShape{240.f, 600.f, 96.f, 20.f, 16.f};
        wave.dir = {1.f, 0.f};
        wave.z = 10.f;
        const auto draw = [&]
        {
            f.rects.clear();
            f.renderSystem.beginFrame();
            WaveRenderer::submit(f.renderSystem, f.registry);
            f.renderSystem.endFrame();
        };
        draw();
        REQUIRE(f.rects.size() == 1);
        CHECK(f.rects[0].rect == FloatRect{{490.f, 342.f}, {20.f, 96.f}});
        f.registry.add<SpriteAssetComponent>(id);
        draw();
        CHECK(f.rects.empty());
    }
}

} // namespace pokemon_rpg
