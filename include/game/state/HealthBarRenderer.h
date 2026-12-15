#pragma once
#include "engine/math/Rect.h"
#include "engine/math/Vec2.h"
#include "engine/render/Color.h"

class Registry;
class RenderSystem;
struct HealthBarConfig;

// Draws the health bar of every combatant (B07, docs/battle/ARCHITECTURE §9):
// for each entity with CombatantComponent, HealthComponent, HealthBarComponent
// and PositionComponent, a background rect and a fill of HealthBarComponent::
// shown times the bar's width, centred above the sprite. World pass, on
// RenderLayer::ForegroundEffects, so the bars draw over every character.
// The maths is in pure functions so it can be tested without a renderer.
namespace HealthBarRenderer
{
    struct BarRects
    {
        FloatRect background;
        FloatRect fill; // left-aligned inside the background
    };

    // The fill colour for a bar `shown` full: high above config.highAbove,
    // mid above config.midAbove, low otherwise.
    Color fillColor(float shown, const HealthBarConfig &config);

    // The bar of an entity at `position` (the bottom centre of its sprite, as
    // sprites are drawn) whose sprite is `spriteHeight` world px tall: centred
    // on x, its bottom `config.margin` above the sprite's top. `shown` is
    // clamped to 0..1.
    BarRects barRects(Vec2f position, float spriteHeight, float shown, const HealthBarConfig &config);

    // Submits every combatant's bar. An entity without a sprite gets its bar
    // above its position.
    void submit(RenderSystem &renderSystem, const Registry &registry, const HealthBarConfig &config);
}
