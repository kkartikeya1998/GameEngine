#include "pokemon_rpg/state/HealthBarRenderer.h"

#include <algorithm>

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/SpriteFrameComponent.h"
#include "engine/render/RenderLayer.h"
#include "engine/render/RenderSystem.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"
#include "pokemon_rpg/ecs/battle/HealthBarAnchorComponent.h"
#include "pokemon_rpg/ecs/battle/HealthBarComponent.h"
#include "pokemon_rpg/ecs/health/HealthComponent.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"

namespace pokemon_rpg
{
using engine::Color;
using engine::EntityID;
using engine::FloatRect;
using engine::PositionComponent;
using engine::Registry;
using engine::RenderLayer;
using engine::RenderSystem;
using engine::SpriteAssetComponent;
using engine::SpriteFrameComponent;
using engine::Vec2f;

Color HealthBarRenderer::fillColor(float shown, const HealthBarConfig &config)
{
    if (shown > config.highAbove)
        return config.high;
    if (shown > config.midAbove)
        return config.mid;
    return config.low;
}

float HealthBarRenderer::anchorHeight(const SpriteFrameComponent *frame, const SpriteAssetComponent *asset,
                                      const HealthBarAnchorComponent *anchor)
{
    if (!asset)
        return 0.f;
    if (anchor)
        return anchor->offset * asset->renderScale;
    if (frame)
        return (static_cast<float>(frame->textureRect.size.y) - frame->offset.y) * asset->renderScale;
    return 0.f;
}

HealthBarRenderer::BarRects HealthBarRenderer::barRects(Vec2f position, float anchorHeight, float shown,
                                                        const HealthBarConfig &config)
{
    const Vec2f topLeft{position.x - config.width / 2.f,
                        position.y - anchorHeight - config.margin - config.border - config.height};
    const float fillWidth = std::clamp(shown, 0.f, 1.f) * config.width;
    const FloatRect border{{topLeft.x - config.border, topLeft.y - config.border},
                           {config.width + 2.f * config.border, config.height + 2.f * config.border}};
    return BarRects{border, FloatRect{topLeft, {config.width, config.height}},
                    FloatRect{topLeft, {fillWidth, config.height}}};
}

void HealthBarRenderer::submit(RenderSystem &renderSystem, const Registry &registry, const HealthBarConfig &config)
{
    registry.each<CombatantComponent, HealthComponent, HealthBarComponent, PositionComponent>(
        [&](EntityID id, const CombatantComponent &, const HealthComponent &, const HealthBarComponent &bar,
            const PositionComponent &pos)
    {
        const float above = anchorHeight(registry.get<SpriteFrameComponent>(id), registry.get<SpriteAssetComponent>(id),
                                         registry.get<HealthBarAnchorComponent>(id));
        // Over the sprite, which is drawn raised by its z (docs/10_height H04).
        const auto *elevation = registry.get<ElevationComponent>(id);
        const float z = elevation ? elevation->z : 0.f;
        const BarRects rects = barRects({pos.x, pos.y - z}, above, bar.shown, config);
        // Depth = the entity's ground y, as for sprites: a lower combatant's bar draws over a higher one's.
        // Same z for the three rects: they draw in submission order, outline first.
        if (config.border > 0.f)
            renderSystem.submitRect(RenderLayer::ForegroundEffects, pos.y, rects.border.position.x,
                                    rects.border.position.y, rects.border.size.x, rects.border.size.y,
                                    config.borderColor);
        renderSystem.submitRect(RenderLayer::ForegroundEffects, pos.y, rects.background.position.x,
                                rects.background.position.y, rects.background.size.x, rects.background.size.y,
                                config.background);
        if (rects.fill.size.x > 0.f)
            renderSystem.submitRect(RenderLayer::ForegroundEffects, pos.y, rects.fill.position.x,
                                    rects.fill.position.y, rects.fill.size.x, rects.fill.size.y,
                                    fillColor(bar.shown, config));
    });
}

} // namespace pokemon_rpg
