// Tests for AimMarkerRenderer (pokemon_rpg/state/AimMarkerRenderer.h): the marker at
// the player's aim, drawn only while the player is in a battle (B10).
#include <doctest/doctest.h>

#include <memory>
#include <optional>
#include <vector>

#include "engine/assets/FileSystemAssetResolver.h"
#include "engine/ecs/Registry.h"
#include "engine/render/IRenderer.h"
#include "engine/render/RenderSystem.h"
#include "engine/resources/ResourceCache.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"
#include "pokemon_rpg/state/AimMarkerRenderer.h"

namespace pokemon_rpg
{
using engine::CameraView;
using engine::Color;
using engine::EntityID;
using engine::FileSystemAssetResolver;
using engine::FloatRect;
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
    };

    // Records the flat rects it is asked to draw.
    class RectRecorder : public IRenderer
    {
    public:
        explicit RectRecorder(std::vector<DrawnRect> &rects) : rects_(rects) {}

        void clear() override {}
        void beginWorldView(const CameraView &) override {}
        void setDefaultView() override {}
        void drawSprite(const SpriteDraw &) override {}
        void drawDebugRect(float, float, float, float) override {}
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
        std::vector<DrawnRect> &rects_; // the test's, declared before the RenderSystem
    };
}

TEST_SUITE("AimMarker")
{
    TEST_CASE("the marker is the configured size, centred on the aim")
    {
        AimMarkerConfig config;
        config.width = 12.f;
        config.height = 6.f;
        const FloatRect rect = AimMarkerRenderer::markerRect({100.f, 50.f}, config);
        CHECK(rect.position == Vec2f{94.f, 47.f});
        CHECK(rect.size == Vec2f{12.f, 6.f});
    }

    TEST_CASE("submit draws the marker in the configured colour while the player is a combatant, and nothing otherwise")
    {
        std::vector<DrawnRect> rects;
        FileSystemAssetResolver resolver("");
        ResourceCache resources(resolver);
        RenderSystem renderSystem(std::make_unique<RectRecorder>(rects), resources, 16);
        AimMarkerConfig config;
        config.color = Color{1, 2, 3, 4};

        Registry registry;
        const EntityID player = registry.create();
        auto draw = [&]
        {
            rects.clear();
            renderSystem.beginFrame();
            AimMarkerRenderer::submit(renderSystem, registry, player, {100.f, 50.f}, config);
            renderSystem.endFrame();
        };

        draw(); // not in a battle
        CHECK(rects.empty());

        registry.add<CombatantComponent>(player);
        draw();
        REQUIRE(rects.size() == 1);
        CHECK(rects[0].rect == AimMarkerRenderer::markerRect({100.f, 50.f}, config));
        CHECK(rects[0].color == config.color);

        registry.destroy(player);
        draw(); // a dead id
        CHECK(rects.empty());
    }
}

} // namespace pokemon_rpg
