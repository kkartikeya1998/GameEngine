#include "pokemon_rpg/state/AimMarkerRenderer.h"

#include "engine/ecs/Registry.h"
#include "engine/render/RenderLayer.h"
#include "engine/render/RenderSystem.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"

namespace pokemon_rpg
{
using engine::EntityID;
using engine::FloatRect;
using engine::Registry;
using engine::RenderLayer;
using engine::RenderSystem;
using engine::Vec2f;

FloatRect AimMarkerRenderer::markerRect(Vec2f aim, const AimMarkerConfig &config)
{
    return FloatRect{{aim.x - config.width / 2.f, aim.y - config.height / 2.f}, {config.width, config.height}};
}

void AimMarkerRenderer::submit(RenderSystem &renderSystem, const Registry &registry, EntityID player, Vec2f aim,
                               const AimMarkerConfig &config)
{
    if (!registry.alive(player) || !registry.has<CombatantComponent>(player))
        return;
    const FloatRect rect = markerRect(aim, config);
    // z = the aim's y, as for the bars: depth among the effects goes by y.
    renderSystem.submitRect(RenderLayer::ForegroundEffects, aim.y, rect.position.x, rect.position.y, rect.size.x,
                            rect.size.y, config.color);
}

} // namespace pokemon_rpg
