#include "game/state/HealthBarRenderer.h"

#include <algorithm>

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/SpriteFrameComponent.h"
#include "engine/render/RenderLayer.h"
#include "engine/render/RenderSystem.h"
#include "game/core/GameConfig.h"
#include "game/ecs/battle/CombatantComponent.h"
#include "game/ecs/battle/HealthBarComponent.h"
#include "game/ecs/health/HealthComponent.h"

Color HealthBarRenderer::fillColor(float shown, const HealthBarConfig &config)
{
    if (shown > config.highAbove)
        return config.high;
    if (shown > config.midAbove)
        return config.mid;
    return config.low;
}

HealthBarRenderer::BarRects HealthBarRenderer::barRects(Vec2f position, float spriteHeight, float shown,
                                                        const HealthBarConfig &config)
{
    const Vec2f topLeft{position.x - config.width / 2.f,
                        position.y - spriteHeight - config.margin - config.border - config.height};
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
        float spriteHeight = 0.f; // drawn bottom-centred at the position, so its top is this far above it
        const auto *frame = registry.get<SpriteFrameComponent>(id);
        const auto *asset = registry.get<SpriteAssetComponent>(id);
        if (frame && asset)
            spriteHeight = static_cast<float>(frame->textureRect.size.y) * asset->renderScale;

        const BarRects rects = barRects({pos.x, pos.y}, spriteHeight, bar.shown, config);
        // z = the entity's y, as for sprites: a lower combatant's bar draws over a higher one's.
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
