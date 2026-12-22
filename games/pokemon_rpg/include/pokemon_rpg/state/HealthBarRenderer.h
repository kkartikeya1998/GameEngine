#pragma once
#include "engine/math/Rect.h"
#include "engine/math/Vec2.h"
#include "engine/render/Color.h"

namespace engine { class Registry; }
namespace engine { class RenderSystem; }

namespace pokemon_rpg
{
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

    // The bar of an entity at `position` whose head is `head` world px above it
    // (HeadHeight.h): centred on x, the outline's bottom `config.margin` above
    // the head. `shown` is clamped to 0..1.
    BarRects barRects(engine::Vec2f position, float head, float shown, const HealthBarConfig &config);

    // Submits every combatant's bar, over its head where that is drawn
    // (drawnHeadHeight: raised by its elevation's z, docs/10_height H04), but not
    // past the map's top edge (world y 0): there it is over the head's picture (D232).
    void submit(engine::RenderSystem &renderSystem, const engine::Registry &registry, const HealthBarConfig &config);
}

} // namespace pokemon_rpg
