#include "pokemon_rpg/state/WaveRenderer.h"

#include <algorithm>

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/render/Color.h"
#include "engine/render/RenderLayer.h"
#include "engine/render/RenderSystem.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/ecs/battle/WaveComponent.h"
#include "pokemon_rpg/ecs/battle/WaveSystem.h"
#include "pokemon_rpg/state/BattleAreaRenderer.h"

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

    // The line along the inside of `box`'s edge; one wider than half of it fills it.
    void submitEdge(RenderSystem &renderSystem, const FloatRect &box, float depth, const BattleAreaConfig &look)
    {
        if (look.line.a == 0)
            return;
        const float line = std::min({look.lineWidth, box.size.x / 2.f, box.size.y / 2.f});
        const FloatRect inside{{box.position.x + line, box.position.y + line},
                               {box.size.x - 2.f * line, box.size.y - 2.f * line}};
        for (const FloatRect &side : BattleAreaRenderer::frame(box, inside))
            if (side.size.x > 0.f && side.size.y > 0.f)
                renderSystem.submitRect(RenderLayer::GroundDecoration, depth, side.position.x, side.position.y,
                                        side.size.x, side.size.y, look.line);
    }
}

FloatRect WaveRenderer::rectOf(Vec2f centre, const WaveShape &shape, float z)
{
    const AABB box = WaveSystem::footprintOf(centre, shape);
    return FloatRect{{box.x, box.y - z}, {box.width, box.height}};
}

void WaveRenderer::submit(RenderSystem &renderSystem, const Registry &registry, const BattleAreaConfig &look)
{
    registry.each<WaveComponent, PositionComponent>(
        [&](EntityID id, const WaveComponent &wave, const PositionComponent &pos)
    {
        const FloatRect rect = rectOf({pos.x, pos.y}, wave.shape, wave.z);
        submitEdge(renderSystem, rect, pos.y, look);
        if (registry.has<SpriteAssetComponent>(id))
            return; // it has art, drawn with the other sprites
        renderSystem.submitRect(RenderLayer::Projectiles, pos.y, rect.position.x, rect.position.y, rect.size.x,
                                rect.size.y, kWater);
    });
}

} // namespace pokemon_rpg
