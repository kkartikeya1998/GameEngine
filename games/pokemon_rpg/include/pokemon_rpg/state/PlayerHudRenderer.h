#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

#include "engine/ecs/EntityID.h"
#include "engine/math/Vec2.h"
#include "engine/render/Color.h"
#include "engine/resources/ResourceHandles.h"
#include "pokemon_rpg/state/HudBar.h"

namespace engine { class AssetDatabase; }
namespace engine { class Registry; }
namespace engine { class RenderSystem; }

namespace pokemon_rpg
{
enum class Growth : std::uint8_t;
struct HealthBarConfig;
struct PlayerHudConfig;

// Draws the player HUD (E06, docs/06_exp_evo/ARCHITECTURE §9): in screen space,
// bottom left, the player's Pokemon's species name and level on one line
// ("Squirtle  Lv. 5"), under it its HP bar (group_battle G06, D134), and under
// that a thin bar of the way from the start of its level to the next. The HP bar
// shows the real HP, in and out of a battle, without easing. On RenderLayer::ScreenOverlay, so an overlay's dim and
// panels draw over it. Nothing while the player has no CreatureComponent.
// After a level up, a gold "Lv. N!" notice above the name line, which rises
// and fades (LevelUpNotice keeps its time).
// The maths is in pure functions so it can be tested without a renderer.
namespace PlayerHudRenderer
{
    struct HudLayout
    {
        engine::Vec2f text; // the text line's top left
        HudBar hp;
        HudBar exp;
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

    // The HUD in a `viewport`-sized screen: the exp bar's outline `marginX` from
    // the left and `marginY` above the bottom, the HP bar's `gap` above that, the
    // text `gap` above the HP bar's. The fractions are clamped to 0..1.
    HudLayout layout(engine::Vec2f viewport, float hpFraction, float expFraction, const PlayerHudConfig &config);

    // How many of the player's team can still fight (D231): "Team 2/3".
    std::string teamText(std::size_t able, std::size_t size);

    // Its top left in a `viewport`-sized screen: right of the bars, its bottom level with the exp bar's.
    engine::Vec2f teamPosition(engine::Vec2f viewport, const PlayerHudConfig &config);
    // How far right of the longer bar's outline it is, in px.
    inline constexpr float kTeamGap = 12.f;

    // Submits it, in the HUD's colour and size; nothing for a team of one, or if `font` isn't valid.
    void submitTeam(engine::RenderSystem &renderSystem, engine::FontHandle font, std::size_t able, std::size_t size,
                    const PlayerHudConfig &config);

    // Submits the HUD of `player`, with `notice` if there is one. The HP bar's fill
    // has `healthBar`'s colours (HealthBarRenderer::fillColor). A bar whose
    // component the player lacks is empty. The text (and the notice) only if
    // `font` is valid.
    void submit(engine::RenderSystem &renderSystem, const engine::Registry &registry, const engine::AssetDatabase &assets, engine::EntityID player,
                engine::FontHandle font, const PlayerHudConfig &config, const HealthBarConfig &healthBar,
                std::optional<Notice> notice = std::nullopt);
}

} // namespace pokemon_rpg
