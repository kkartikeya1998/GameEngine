// Tests for the health bars (B07): HealthBarSystem (pokemon_rpg/ecs/battle/
// HealthBarSystem.h) eases the fill, HealthBarRenderer (pokemon_rpg/state/
// HealthBarRenderer.h) picks its colour and rectangles and submits them.
#include <doctest/doctest.h>

#include <memory>
#include <optional>
#include <vector>

#include "engine/assets/FileSystemAssetResolver.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/SpriteFrameComponent.h"
#include "engine/render/IRenderer.h"
#include "engine/render/RenderSystem.h"
#include "engine/resources/ResourceCache.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"
#include "pokemon_rpg/ecs/battle/HealthBarAnchorComponent.h"
#include "pokemon_rpg/ecs/battle/HealthBarComponent.h"
#include "pokemon_rpg/ecs/battle/HealthBarSystem.h"
#include "pokemon_rpg/ecs/graphics/HeadHeight.h"
#include "pokemon_rpg/ecs/health/HealthComponent.h"
#include "pokemon_rpg/state/HealthBarRenderer.h"

namespace pokemon_rpg
{
using engine::CameraView;
using engine::Color;
using engine::EntityID;
using engine::FileSystemAssetResolver;
using engine::FloatRect;
using engine::IntRect;
using engine::IRenderer;
using engine::PositionComponent;
using engine::Registry;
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

    // A combatant at (100, 200) whose sprite is 32 px tall at scale 2.
    EntityID addCombatant(Registry &registry, int hp, int maxHP, float shown)
    {
        const EntityID id = registry.create();
        registry.add<CombatantComponent>(id);
        registry.add<HealthComponent>(id, hp, maxHP);
        registry.add<HealthBarComponent>(id).shown = shown;
        registry.add<PositionComponent>(id, 100.f, 200.f);
        registry.add<SpriteFrameComponent>(id, "idle", "", IntRect{{0, 0}, {16, 32}}, 16);
        registry.add<SpriteAssetComponent>(id, "creature", RenderLayer::Characters, 2.f);
        return id;
    }
}

TEST_SUITE("HealthBar")
{
    TEST_CASE("a new bar is full")
    {
        CHECK(HealthBarComponent{}.shown == 1.f);
    }

    TEST_CASE("easing moves towards the target at the rate, and never past it")
    {
        CHECK(HealthBarSystem::ease(1.f, 0.5f, 1.f, 0.1f) == doctest::Approx(0.9f));
        CHECK(HealthBarSystem::ease(0.2f, 0.5f, 1.f, 0.1f) == doctest::Approx(0.3f)); // a heal fills it
        CHECK(HealthBarSystem::ease(0.55f, 0.5f, 1.f, 0.1f) == 0.5f);                  // stops at the target
        CHECK(HealthBarSystem::ease(0.45f, 0.5f, 1.f, 0.1f) == 0.5f);
        CHECK(HealthBarSystem::ease(0.5f, 0.5f, 1.f, 0.1f) == 0.5f);
        CHECK(HealthBarSystem::ease(1.f, 0.f, 2.f, 0.25f) == doctest::Approx(0.5f)); // the rate scales the step
    }

    TEST_CASE("the target is currentHP / maxHP, and 0 without a max")
    {
        CHECK(HealthBarSystem::targetOf(HealthComponent{12, 24}) == doctest::Approx(0.5f));
        CHECK(HealthBarSystem::targetOf(HealthComponent{24, 24}) == 1.f);
        CHECK(HealthBarSystem::targetOf(HealthComponent{0, 24}) == 0.f);
        CHECK(HealthBarSystem::targetOf(HealthComponent{5, 0}) == 0.f);
    }

    TEST_CASE("the system drains a full bar towards the HP over frames, and skips a bar without health")
    {
        Registry registry;
        const EntityID hurt = registry.create();
        registry.add<HealthComponent>(hurt, 12, 24);
        registry.add<HealthBarComponent>(hurt); // starts full
        const EntityID noHealth = registry.create();
        registry.add<HealthBarComponent>(noHealth).shown = 0.7f;

        HealthBarSystem::update(registry, 1.f, 0.25f);
        CHECK(registry.get<HealthBarComponent>(hurt)->shown == doctest::Approx(0.75f));
        CHECK(registry.get<HealthBarComponent>(noHealth)->shown == 0.7f);

        for (int i = 0; i < 10; ++i)
            HealthBarSystem::update(registry, 1.f, 0.25f);
        CHECK(registry.get<HealthBarComponent>(hurt)->shown == doctest::Approx(0.5f));
        CHECK(registry.get<HealthBarComponent>(noHealth)->shown == 0.7f);
    }

    TEST_CASE("the fill is high above 50 %, mid above 20 %, low at 20 % and below")
    {
        const HealthBarConfig config;
        CHECK(HealthBarRenderer::fillColor(1.f, config) == config.high);
        CHECK(HealthBarRenderer::fillColor(0.51f, config) == config.high);
        CHECK(HealthBarRenderer::fillColor(0.5f, config) == config.mid);
        CHECK(HealthBarRenderer::fillColor(0.21f, config) == config.mid);
        CHECK(HealthBarRenderer::fillColor(0.2f, config) == config.low);
        CHECK(HealthBarRenderer::fillColor(0.f, config) == config.low);
        CHECK(config.high != config.mid);
        CHECK(config.mid != config.low);
    }

    TEST_CASE("the bar is centred above the sprite's top, by the margin, and the fill is shown times its width")
    {
        HealthBarConfig config;
        config.width = 64.f;
        config.height = 4.f;
        config.border = 1.f;
        config.margin = 2.f;
        // Bottom centre (100, 200), a sprite 32 px tall at scale 2: its top is at y = 136, the
        // outline's bottom at 134, the box's at 133.
        const HealthBarRenderer::BarRects rects = HealthBarRenderer::barRects({100.f, 200.f}, 64.f, 0.25f, config);
        CHECK(rects.border == FloatRect{{67.f, 128.f}, {66.f, 6.f}});
        CHECK(rects.background == FloatRect{{68.f, 129.f}, {64.f, 4.f}}); // a full bar: the max HP
        CHECK(rects.fill == FloatRect{{68.f, 129.f}, {16.f, 4.f}});

        CHECK(HealthBarRenderer::barRects({100.f, 200.f}, 64.f, 1.5f, config).fill.size.x == 64.f);
        CHECK(HealthBarRenderer::barRects({100.f, 200.f}, 64.f, -1.f, config).fill.size.x == 0.f);
    }

    TEST_CASE("the bar's anchor is the healthBar offset times the sprite's scale, else the frame's top")
    {
        const SpriteFrameComponent frame("idle", "", IntRect{{0, 0}, {16, 32}}, 16);
        const SpriteAssetComponent asset("creature", RenderLayer::Characters, 2.f);
        const HealthBarAnchorComponent anchor{20.f};
        CHECK(headHeight(&frame, &asset, &anchor) == 40.f); // the offset wins
        CHECK(headHeight(nullptr, &asset, &anchor) == 40.f);
        CHECK(headHeight(&frame, &asset, nullptr) == 64.f); // the frame: 32 px at scale 2
        CHECK(headHeight(&frame, nullptr, &anchor) == 0.f); // no scale: at the position
        CHECK(headHeight(nullptr, nullptr, nullptr) == 0.f);
    }

    TEST_CASE("the frame's top follows the frame's offset, which moves where it is drawn - the anchor doesn't")
    {
        SpriteFrameComponent frame("attack", "", IntRect{{0, 0}, {16, 32}}, 16);
        frame.offset = Vec2f{3.f, 10.f}; // drawn 10 image px lower
        const SpriteAssetComponent asset("creature", RenderLayer::Characters, 2.f);
        CHECK(headHeight(&frame, &asset, nullptr) == 44.f); // (32 - 10) px at scale 2
        frame.offset = Vec2f{0.f, -4.f}; // drawn higher
        CHECK(headHeight(&frame, &asset, nullptr) == 72.f);
        const HealthBarAnchorComponent anchor{20.f}; // measured from the feet, which the offset keeps in place
        CHECK(headHeight(&frame, &asset, &anchor) == 40.f);
    }

    TEST_CASE("a combatant with a healthBar anchor gets its bar above the anchor, not the frame")
    {
        std::vector<DrawnRect> rects;
        FileSystemAssetResolver resolver("");
        ResourceCache resources(resolver);
        RenderSystem renderSystem(std::make_unique<RectRecorder>(rects), resources, 16);
        const HealthBarConfig config;

        Registry registry;
        const EntityID id = addCombatant(registry, 24, 24, 1.f);
        registry.add<HealthBarAnchorComponent>(id, 20.f); // 20 image px at scale 2

        renderSystem.beginFrame();
        HealthBarRenderer::submit(renderSystem, registry, config);
        renderSystem.endFrame();

        REQUIRE(rects.size() == 3);
        CHECK(rects[0].rect == HealthBarRenderer::barRects({100.f, 200.f}, 40.f, 1.f, config).border);
    }

    TEST_CASE("under the map's top edge the bar of a tall one stays on the map (D232)")
    {
        std::vector<DrawnRect> rects;
        FileSystemAssetResolver resolver("");
        ResourceCache resources(resolver);
        RenderSystem renderSystem(std::make_unique<RectRecorder>(rects), resources, 16);
        const HealthBarConfig config;

        Registry registry;
        const EntityID id = addCombatant(registry, 24, 24, 1.f);
        registry.add<HealthBarAnchorComponent>(id, 150.f); // 300 px at scale 2, over a position at y 200

        renderSystem.beginFrame();
        HealthBarRenderer::submit(renderSystem, registry, config);
        renderSystem.endFrame();

        REQUIRE(rects.size() == 3);
        CHECK(rects[0].rect.position.y == doctest::Approx(0.f));
        CHECK(rects[0].rect.size == HealthBarRenderer::barRects({100.f, 200.f}, 0.f, 1.f, config).border.size);
    }

    TEST_CASE("submit draws an outline, a background and a fill for each combatant, and nothing for others")
    {
        std::vector<DrawnRect> rects;
        FileSystemAssetResolver resolver("");
        ResourceCache resources(resolver);
        RenderSystem renderSystem(std::make_unique<RectRecorder>(rects), resources, 16);
        const HealthBarConfig config;

        Registry registry;
        addCombatant(registry, 24, 24, 1.f);
        const EntityID notFighting = registry.create(); // a bar but no CombatantComponent
        registry.add<HealthComponent>(notFighting, 10, 10);
        registry.add<HealthBarComponent>(notFighting);
        registry.add<PositionComponent>(notFighting, 0.f, 0.f);

        renderSystem.beginFrame();
        HealthBarRenderer::submit(renderSystem, registry, config);
        renderSystem.endFrame();

        const HealthBarRenderer::BarRects expected = HealthBarRenderer::barRects({100.f, 200.f}, 64.f, 1.f, config);
        REQUIRE(rects.size() == 3);
        CHECK(rects[0].rect == expected.border);
        CHECK(rects[0].color == config.borderColor);
        CHECK(rects[1].rect == expected.background);
        CHECK(rects[1].color == config.background);
        CHECK(rects[2].rect == expected.fill);
        CHECK(rects[2].color == config.high);
    }

    TEST_CASE("an empty bar draws only its outline and background, and no border draws no outline")
    {
        std::vector<DrawnRect> rects;
        FileSystemAssetResolver resolver("");
        ResourceCache resources(resolver);
        RenderSystem renderSystem(std::make_unique<RectRecorder>(rects), resources, 16);
        const HealthBarConfig config;

        Registry registry;
        addCombatant(registry, 0, 24, 0.f);

        renderSystem.beginFrame();
        HealthBarRenderer::submit(renderSystem, registry, config);
        renderSystem.endFrame();

        REQUIRE(rects.size() == 2);
        CHECK(rects[0].color == config.borderColor);
        CHECK(rects[1].color == config.background);

        HealthBarConfig noBorder;
        noBorder.border = 0.f;
        rects.clear();
        renderSystem.beginFrame();
        HealthBarRenderer::submit(renderSystem, registry, noBorder);
        renderSystem.endFrame();
        REQUIRE(rects.size() == 1);
        CHECK(rects[0].color == noBorder.background);
    }
}

} // namespace pokemon_rpg
