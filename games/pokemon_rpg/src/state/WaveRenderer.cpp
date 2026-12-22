#include "pokemon_rpg/state/WaveRenderer.h"

#include <algorithm>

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
using engine::Color;
using engine::EntityID;
using engine::FloatRect;
using engine::PositionComponent;
using engine::Registry;
using engine::RenderLayer;
using engine::RenderSystem;
using engine::SpriteAssetComponent;
using engine::Vec2f;
namespace Shapes = engine::Shapes;

namespace
{
    constexpr Color kWater{56, 136, 248, 150};
}

FloatRect WaveRenderer::rectOf(Vec2f centre, Vec2f dir, const WaveShape &shape, float z)
{
    const Shapes::Quad corners = WaveSystem::footprintOf(centre, dir, shape);
    const auto [left, right] = std::ranges::minmax(corners, {}, &Vec2f::x);
    const auto [top, bottom] = std::ranges::minmax(corners, {}, &Vec2f::y);
    return FloatRect{{left.x, top.y - z}, {right.x - left.x, bottom.y - top.y}};
}

void WaveRenderer::submit(RenderSystem &renderSystem, const Registry &registry)
{
    registry.each<WaveComponent, PositionComponent>(
        [&](EntityID id, const WaveComponent &wave, const PositionComponent &pos)
    {
        if (registry.has<SpriteAssetComponent>(id))
            return; // it has art, drawn with the other sprites
        const FloatRect rect = rectOf({pos.x, pos.y}, wave.dir, wave.shape, wave.z);
        renderSystem.submitRect(RenderLayer::Projectiles, pos.y, rect.position.x, rect.position.y, rect.size.x,
                                rect.size.y, kWater);
    });
}

} // namespace pokemon_rpg
