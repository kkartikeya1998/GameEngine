#pragma once
#include <cstdint>

namespace engine { class RenderSystem; }

namespace pokemon_rpg
{
enum class BattlePhase : std::uint8_t;

// Draws the fade of a battle with a venue (trainer_battle T06b, D152): one black
// rect over the whole screen in its Intro and Outro, from clear to black and back.
// The world changes halfway through (IBattleStage::enter and leave). Nothing in
// any other phase, so nothing in the open world.
// The maths is a pure function so it can be tested without a renderer.
namespace BattleFadeRenderer
{
    // The part of the phase, around its middle, in which the screen is all
    // black. The world changes in the first fixed step past the middle, and a
    // slow frame runs several steps, so the first frame that shows the change is
    // drawn a little later. With fades of 0.3 s this covers 0.06 s, 3 steps.
    inline constexpr float kBlack = 0.2f;

    // On RenderLayer::ScreenOverlay above the HUD (0), and below the panels of a
    // menu opened meanwhile (from 1, UISystem).
    inline constexpr float kDepth = 0.5f;

    // How opaque the black is, 0..1, `progress` (BattleDirector::phaseProgress)
    // through `phase`.
    float opacity(BattlePhase phase, float progress);

    // Submits the rect, unless it is clear.
    void submit(engine::RenderSystem &renderSystem, BattlePhase phase, float progress);
}

} // namespace pokemon_rpg
