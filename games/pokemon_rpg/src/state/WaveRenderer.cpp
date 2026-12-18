#include "pokemon_rpg/state/WaveRenderer.h"

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/render/Color.h"
#include "engine/render/RenderLayer.h"
#include "engine/render/RenderSystem.h"
#include "pokemon_rpg/ecs/battle/WaveComponent.h"
#include "pokemon_rpg/ecs/battle/WaveSystem.h"

namespace pokemon_rpg
{
using engine::AABB;
using engine::Color;
using engine::EntityID;
using engine::FloatRect;
using engine::PositionComponent;
using engine::Registry;
using engine::RenderLayer;
using engine::RenderSystem;
using engine::SpriteAssetComponent;
using engine::Vec2f;

namespace
{
    constexpr Color kWater{56, 136, 248, 150};
}

FloatRect WaveRenderer::rectOf(Vec2f centre, const WaveShape &shape, float z)
{
    const AABB box = WaveSystem::footprintOf(centre, shape);
    return FloatRect{{box.x, box.y - z}, {box.width, box.height}};
}

void WaveRenderer::submit(RenderSystem &renderSystem, const Registry &registry)
{
    registry.each<WaveComponent, PositionComponent>(
        [&](EntityID id, const WaveComponent &wave, const PositionComponent &pos)
    {
        if (registry.has<SpriteAssetComponent>(id))
            return; // it has art, drawn with the other sprites
        const FloatRect rect = rectOf({pos.x, pos.y}, wave.shape, wave.z);
        renderSystem.submitRect(RenderLayer::Projectiles, pos.y, rect.position.x, rect.position.y, rect.size.x,
                                rect.size.y, kWater);
    });
}

} // namespace pokemon_rpg
