#pragma once
#include <cstdint>
#include <string>

#include "engine/ecs/EntityID.h"
#include "engine/math/Rect.h"
#include "engine/math/Vec2.h"
#include "engine/resources/ResourceHandles.h"

namespace engine { class AssetDatabase; }
namespace engine { class Registry; }
namespace engine { class RenderSystem; }

namespace pokemon_rpg
{
enum class Growth : std::uint8_t;
struct PlayerHudConfig;

// Draws the player HUD (E06, docs/exp_evo/ARCHITECTURE §9): in screen space,
// bottom left, the player's Pokemon's species name and level on one line
// ("Squirtle  Lv. 5") and under it a thin bar of the way from the start of its
// level to the next. On RenderLayer::ScreenOverlay, so an overlay's dim and
// panels draw over it. Nothing while the player has no CreatureComponent.
// The maths is in pure functions so it can be tested without a renderer.
namespace PlayerHudRenderer
{
    struct HudLayout
    {
        engine::Vec2f text;           // the text line's top left
        engine::FloatRect border;     // the bar's outline: the background grown by config.border on every side
        engine::FloatRect background; // the full bar
        engine::FloatRect fill;       // left-aligned inside the background
    };

    // How far `exp` (total) is from the start of `level` to the start of
    // level + 1 on `growth`'s curve, 0..1. Always 1 at Experience::kMaxLevel.
    float expFraction(Growth growth, int level, int exp);

    // "<name>  Lv. <level>".
    std::string label(const std::string &name, int level);

    // The HUD in a `viewport`-sized screen: the bar's outline `marginX` from
    // the left and `marginY` above the bottom, the text `gap` above the outline.
    // `fraction` is clamped to 0..1.
    HudLayout layout(engine::Vec2f viewport, float fraction, const PlayerHudConfig &config);

    // Submits the HUD of `player`. The text only if `font` is valid.
    void submit(engine::RenderSystem &renderSystem, const engine::Registry &registry, const engine::AssetDatabase &assets, engine::EntityID player,
                engine::FontHandle font, const PlayerHudConfig &config);
}

} // namespace pokemon_rpg
