#pragma once
#include "engine/math/Rect.h"
#include "engine/math/Vec2.h"

namespace engine { class Registry; }
namespace engine { class RenderSystem; }

namespace pokemon_rpg
{
struct BattleAreaConfig;
struct WaveShape;

// Draws, in the world pass, what a wave's art doesn't show:
//   - the edge of the square it hits, with the line of the battle's area (its
//     width and colour), on the ground under shadows and creatures
//     (RenderLayer::GroundDecoration);
//   - a wave without art (its move names no "travel" effect) as a translucent
//     blue square over the characters (RenderLayer::Projectiles).
namespace WaveRenderer
{
    // A wave's square on the screen plane: its footprint, raised by its z.
    engine::FloatRect rectOf(engine::Vec2f centre, const WaveShape &shape, float z);

    void submit(engine::RenderSystem &renderSystem, const engine::Registry &registry, const BattleAreaConfig &look);
}

} // namespace pokemon_rpg
