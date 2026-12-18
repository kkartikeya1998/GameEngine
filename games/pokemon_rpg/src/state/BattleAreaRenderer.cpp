#include "pokemon_rpg/state/BattleAreaRenderer.h"

#include <algorithm>
#include <cmath>

#include "engine/render/Culling.h"
#include "engine/render/RenderLayer.h"
#include "engine/render/RenderSystem.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/domain/battle/BattleArea.h"

namespace pokemon_rpg
{
using engine::CameraView;
using engine::Color;
using engine::RenderLayer;
using engine::RenderSystem;

float BattleAreaRenderer::coveringRadius(const BattleArea &area, const CameraView &view)
{
    if (!engine::Culling::hasView(view))
        return 0.f;
    // To the corner farthest from the centre, and a little more: the backend
    // draws a circle as a polygon, whose sides are inside it.
    const float dx = std::abs(area.center.x - view.centerX) + view.viewWidth / 2.f;
    const float dy = std::abs(area.center.y - view.centerY) + view.viewHeight / 2.f;
    return std::hypot(dx, dy) * 1.01f;
}

void BattleAreaRenderer::submit(RenderSystem &renderSystem, const BattleArea &area, const CameraView &view,
                                const BattleAreaConfig &config)
{
    const auto ring = [&](RenderLayer layer, float z, float inner, float outer, Color color)
    {
        if (color.a > 0)
            renderSystem.submitRing(layer, z, area.center, inner, outer, color);
    };
    // Depths on the map are its y, so >= 0: these are behind everything on their layer.
    constexpr float behind = -1.f;
    ring(RenderLayer::GroundDecoration, behind, 0.f, area.radius, config.fill);
    ring(RenderLayer::GroundDecoration, behind, std::max(0.f, area.radius - config.lineWidth), area.radius, config.line);
    ring(RenderLayer::ForegroundEffects, behind, area.radius, coveringRadius(area, view), config.outside);
}

} // namespace pokemon_rpg
