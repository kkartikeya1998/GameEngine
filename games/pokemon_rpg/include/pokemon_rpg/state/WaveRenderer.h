#pragma once
#include "engine/math/Rect.h"
#include "engine/math/Vec2.h"

namespace engine { class Registry; }
namespace engine { class RenderSystem; }

namespace pokemon_rpg
{
struct WaveShape;

// Draws every wave without art (its move names no "travel" effect) as a
// translucent blue square over the characters, so that it can be seen. World pass, on RenderLayer::Projectiles.
namespace WaveRenderer
{
    // A wave's square on the screen plane: its footprint, raised by its z.
    engine::FloatRect rectOf(engine::Vec2f centre, const WaveShape &shape, float z);

    void submit(engine::RenderSystem &renderSystem, const engine::Registry &registry);
}

} // namespace pokemon_rpg
