#pragma once
#include <span>
#include <vector>

#include "engine/math/Vec2.h"
#include "engine/render/Color.h"
#include "engine/resources/ResourceHandles.h"
#include "pokemon_rpg/state/HudBar.h"

namespace engine { class AssetDatabase; }
namespace engine { class Registry; }
namespace engine { class RenderSystem; }

namespace pokemon_rpg
{
struct GameConfig;
struct Opponent;
struct OpponentListConfig;

// Draws the list of the running battle's opponents (group_battle G07, D134): in
// screen space, bottom right, one entry for each in joining order, the last at
// the bottom, so the others stay where they are when the first one leaves. An
// entry is the species name and level on one line ("Spearow  Lv. 3") and under
// it the HP bar: the real HP, without easing. One that still waits to join is
// dimmed. On RenderLayer::ScreenOverlay, as the player HUD.
// The maths is in pure functions so it can be tested without a renderer.
namespace OpponentListRenderer
{
    struct EntryLayout
    {
        engine::Vec2f text; // the text line's top left
        HudBar bar;
    };

    // The entries in a `viewport`-sized screen, from the top down: one for each of
    // `hpFractions` (clamped to 0..1). The last bar's outline, `borderWidth`
    // wide, ends at the config's margins from the right and the bottom.
    std::vector<EntryLayout> layout(engine::Vec2f viewport, std::span<const float> hpFractions, float borderWidth,
                                    const OpponentListConfig &config);

    // `color` with `alpha` (0..1) times its opacity.
    engine::Color faded(engine::Color color, float alpha);

    // Submits the list of `opponents` (BattleDirector::opponents; empty: nothing).
    // Sizes are GameConfig::opponentList's, the outline's width and the colours
    // the player HUD's, the fills' colours the health bars'. The names only if
    // `font` is valid. Leaves out one that is gone or has no species.
    void submit(engine::RenderSystem &renderSystem, const engine::Registry &registry,
                const engine::AssetDatabase &assets, std::span<const Opponent> opponents, engine::FontHandle font,
                const GameConfig &config);
}

} // namespace pokemon_rpg
