#pragma once
#include "engine/math/Rect.h"
#include "engine/math/Vec2.h"
#include "engine/render/Color.h"

namespace engine { class Registry; }
namespace engine { class RenderSystem; }
namespace engine { struct SpriteAssetComponent; }
namespace engine { struct SpriteFrameComponent; }

namespace pokemon_rpg
{
struct HealthBarAnchorComponent;
struct HealthBarConfig;

// Draws the health bar of every combatant (B07, docs/05_battle/ARCHITECTURE §9):
// for each entity with CombatantComponent, HealthComponent, HealthBarComponent
// and PositionComponent, an outline, the background box it frames (a full
// bar) and a fill of HealthBarComponent::shown times the box's width, centred
// above the sprite. World pass, on RenderLayer::ForegroundEffects, so the bars
// draw over every character.
// The maths is in pure functions so it can be tested without a renderer.
namespace HealthBarRenderer
{
    struct BarRects
    {
        engine::FloatRect border;     // the outline: the background grown by config.border on every side
        engine::FloatRect background; // the full bar
        engine::FloatRect fill;       // left-aligned inside the background
    };

    // The fill colour for a bar `shown` full: high above config.highAbove,
    // mid above config.midAbove, low otherwise.
    engine::Color fillColor(float shown, const HealthBarConfig &config);

    // How far above its position (world px) an entity's bar goes: the anchor's
    // offset times the sprite's scale if it has a "healthBar" anchor, else the
    // top of the current frame: its height less its offset's y, times the scale
    // (sprites are drawn bottom-centred at the position plus the offset), else
    // 0. Any pointer may be null.
    float anchorHeight(const engine::SpriteFrameComponent *frame, const engine::SpriteAssetComponent *asset,
                       const HealthBarAnchorComponent *anchor);

    // The bar of an entity at `position` whose bar anchor is `anchorHeight`
    // world px above it: centred on x, the outline's bottom `config.margin`
    // above the anchor. `shown` is clamped to 0..1.
    BarRects barRects(engine::Vec2f position, float anchorHeight, float shown, const HealthBarConfig &config);

    // Submits every combatant's bar, above its anchorHeight over its position
    // raised by its elevation's z (where its sprite is drawn, docs/10_height H04).
    void submit(engine::RenderSystem &renderSystem, const engine::Registry &registry, const HealthBarConfig &config);
}

} // namespace pokemon_rpg
