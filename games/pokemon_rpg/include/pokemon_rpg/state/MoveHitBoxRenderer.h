#pragma once
#include "engine/render/Color.h"

namespace engine { class Registry; }
namespace engine { class RenderSystem; }

namespace pokemon_rpg
{
// A debug drawing: the box every move under way hits with, as its system uses it.
// GameplayRenderer submits it in Debug builds only (ENGINE_DEBUG).
//   - a wave: its footprint, turned to its way and dotted, from its z up to its height;
//   - a projectile: the cube around its middle (walls stop the middle, not the cube);
//   - a burst: the ellipse it has grown to, dotted (none in its delay); one
//     that is groundOnly on the ground only, as it has no top;
//   - a cone: the triangle it has come out to, dotted;
//   - a dash, on its way out only: its user's footprint, from its feet up to its reach.
// The footprint is outlined at the bottom of the span and again at its top, raised
// by it; one that has no top shows the bottom only. Not RenderSystem::submitDebugRect:
// that draws up to 20 px outside its box. The outer edge of these lines is the box's.
namespace MoveHitBoxRenderer
{
    inline constexpr engine::Color kColor{255, 0, 255, 255};
    inline constexpr float kLine = 2.f; // world px, along the inside of the edge

    inline constexpr float kDots = 4.f; // world px between the dots of an edge that isn't a box's

    void submit(engine::RenderSystem &renderSystem, const engine::Registry &registry);
}

} // namespace pokemon_rpg
