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
using engine::FloatRect;
using engine::RenderLayer;
using engine::RenderSystem;
namespace Culling = engine::Culling;

namespace
{
    // Depths on the map are its y, so >= 0: this is behind everything on its layer.
    constexpr float kBehind = -1.f;

    void submitCircle(RenderSystem &renderSystem, const BattleArea &area, const CameraView &view,
                      const BattleAreaConfig &config)
    {
        const auto ring = [&](RenderLayer layer, float inner, float outer, Color color)
        {
            if (color.a > 0)
                renderSystem.submitRing(layer, kBehind, area.center, inner, outer, color);
        };
        const float radius = area.radius();
        ring(RenderLayer::GroundDecoration, 0.f, radius, config.fill);
        ring(RenderLayer::GroundDecoration, std::max(0.f, radius - config.lineWidth), radius, config.line);
        ring(RenderLayer::ForegroundEffects, radius, BattleAreaRenderer::coveringRadius(area, view), config.outside);
    }

    void submitRectangle(RenderSystem &renderSystem, const BattleArea &area, const CameraView &view,
                         const BattleAreaConfig &config)
    {
        const auto rect = [&](RenderLayer layer, const FloatRect &r, Color color)
        {
            if (color.a > 0 && r.size.x > 0.f && r.size.y > 0.f)
                renderSystem.submitRect(layer, kBehind, r.position.x, r.position.y, r.size.x, r.size.y, color);
        };
        const FloatRect box = area.bounds();
        rect(RenderLayer::GroundDecoration, box, config.fill);

        // A line wider than half the area fills it.
        const float lineX = std::min(config.lineWidth, area.halfSize.x);
        const float lineY = std::min(config.lineWidth, area.halfSize.y);
        const FloatRect inside{{box.position.x + lineX, box.position.y + lineY},
                               {box.size.x - 2.f * lineX, box.size.y - 2.f * lineY}};
        for (const FloatRect &side : BattleAreaRenderer::frame(box, inside))
            rect(RenderLayer::GroundDecoration, side, config.line);

        if (Culling::hasView(view))
            for (const FloatRect &side : BattleAreaRenderer::frame(Culling::viewRect(view), box))
                rect(RenderLayer::ForegroundEffects, side, config.outside);
    }
}

float BattleAreaRenderer::coveringRadius(const BattleArea &area, const CameraView &view)
{
    if (!Culling::hasView(view))
        return 0.f;
    // To the corner farthest from the centre, and a little more: the backend
    // draws a circle as a polygon, whose sides are inside it.
    const float dx = std::abs(area.center.x - view.centerX) + view.viewWidth / 2.f;
    const float dy = std::abs(area.center.y - view.centerY) + view.viewHeight / 2.f;
    return std::hypot(dx, dy) * 1.01f;
}

std::array<FloatRect, 4> BattleAreaRenderer::frame(const FloatRect &outer, const FloatRect &inner)
{
    const float x0 = outer.position.x;
    const float y0 = outer.position.y;
    const float x1 = x0 + outer.size.x;
    const float y1 = y0 + outer.size.y;
    // The inner one's edges, brought into the outer one.
    const float left = std::clamp(inner.position.x, x0, x1);
    const float top = std::clamp(inner.position.y, y0, y1);
    const float right = std::clamp(inner.position.x + inner.size.x, x0, x1);
    const float bottom = std::clamp(inner.position.y + inner.size.y, y0, y1);
    return {FloatRect{{x0, y0}, {x1 - x0, top - y0}}, FloatRect{{x0, bottom}, {x1 - x0, y1 - bottom}},
            FloatRect{{x0, top}, {left - x0, bottom - top}}, FloatRect{{right, top}, {x1 - right, bottom - top}}};
}

void BattleAreaRenderer::submit(RenderSystem &renderSystem, const BattleArea &area, const CameraView &view,
                                const BattleAreaConfig &config)
{
    switch (area.shape)
    {
    case BattleArea::Shape::Circle: submitCircle(renderSystem, area, view, config); break;
    case BattleArea::Shape::Rectangle: submitRectangle(renderSystem, area, view, config); break;
    }
}

} // namespace pokemon_rpg
