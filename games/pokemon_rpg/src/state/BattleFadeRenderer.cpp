#include "pokemon_rpg/state/BattleFadeRenderer.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "engine/render/RenderLayer.h"
#include "engine/render/RenderSystem.h"
#include "pokemon_rpg/domain/battle/BattleDirector.h"

namespace pokemon_rpg
{
using engine::Color;
using engine::RenderLayer;
using engine::RenderSystem;
using engine::Vec2f;

float BattleFadeRenderer::opacity(BattlePhase phase, float progress)
{
    if (phase != BattlePhase::Intro && phase != BattlePhase::Outro)
        return 0.f;
    const float toEnd = std::min(progress, 1.f - progress); // to the phase's nearer end: at most 0.5
    return std::clamp(toEnd / (0.5f - kBlack / 2.f), 0.f, 1.f);
}

void BattleFadeRenderer::submit(RenderSystem &renderSystem, BattlePhase phase, float progress)
{
    const auto alpha = static_cast<std::uint8_t>(std::lround(255.f * opacity(phase, progress)));
    if (alpha == 0)
        return;
    const Vec2f viewport = renderSystem.viewportSize();
    renderSystem.submitRect(RenderLayer::ScreenOverlay, kDepth, 0.f, 0.f, viewport.x, viewport.y,
                            Color{0, 0, 0, alpha}, /*screenSpace=*/true);
}

} // namespace pokemon_rpg
