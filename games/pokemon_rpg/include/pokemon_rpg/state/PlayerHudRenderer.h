#pragma once
#include <cstdint>
#include <optional>
#include <string>

#include "engine/ecs/EntityID.h"
#include "engine/math/Rect.h"
#include "engine/math/Vec2.h"
#include "engine/render/Color.h"
#include "engine/resources/ResourceHandles.h"

namespace engine { class AssetDatabase; }
namespace engine { class Registry; }
namespace engine { class RenderSystem; }

namespace pokemon_rpg
{
enum class Growth : std::uint8_t;
struct PlayerHudConfig;

// Draws the player HUD (E06, docs/06_exp_evo/ARCHITECTURE §9): in screen space,
// bottom left, the player's Pokemon's species name and level on one line
// ("Squirtle  Lv. 5") and under it a thin bar of the way from the start of its
// level to the next. On RenderLayer::ScreenOverlay, so an overlay's dim and
// panels draw over it. Nothing while the player has no CreatureComponent.
// After a level up, a gold "Lv. N!" notice above the name line, which rises
// and fades (LevelUpNotice keeps its time).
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

    // A level-up notice being shown: the level reached and how far through
    // its time it is, 0 (just reached) to 1 (gone).
    struct Notice
    {
        int level = 0;
        float progress = 0.f;
    };

    // How far `exp` (total) is from the start of `level` to the start of
    // level + 1 on `growth`'s curve, 0..1. Always 1 at Experience::kMaxLevel.
    float expFraction(Growth growth, int level, int exp);

    // "<name>  Lv. <level>".
    std::string label(const std::string &name, int level);

    // "Lv. <level>!".
    std::string noticeText(int level);

    // Where a notice `progress` through its time goes: at the text line's x,
    // one line (textSize + gap) above it, risen kNoticeRise px by its end.
    engine::Vec2f noticePosition(const HudLayout &hud, float progress, const PlayerHudConfig &config);
    // How far a notice rises over its time, in px.
    inline constexpr float kNoticeRise = 12.f;

    // A notice's colour `progress` through its time: gold, opaque for the
    // first half, then fading to transparent at 1.
    engine::Color noticeColor(float progress);

    // The HUD in a `viewport`-sized screen: the bar's outline `marginX` from
    // the left and `marginY` above the bottom, the text `gap` above the outline.
    // `fraction` is clamped to 0..1.
    HudLayout layout(engine::Vec2f viewport, float fraction, const PlayerHudConfig &config);

    // Submits the HUD of `player`, with `notice` if there is one. The text
    // (and the notice) only if `font` is valid.
    void submit(engine::RenderSystem &renderSystem, const engine::Registry &registry, const engine::AssetDatabase &assets, engine::EntityID player,
                engine::FontHandle font, const PlayerHudConfig &config, std::optional<Notice> notice = std::nullopt);
}

} // namespace pokemon_rpg
