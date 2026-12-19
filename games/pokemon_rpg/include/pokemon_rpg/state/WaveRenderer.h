#pragma once
#include "engine/math/Rect.h"
#include "engine/math/Vec2.h"

namespace engine { class Registry; }
namespace engine { class RenderSystem; }

namespace pokemon_rpg
{
struct WaveShape;

// Draws, in the world pass, a wave without art (its move names no "travel" effect) as
// a translucent blue box over the characters (RenderLayer::Projectiles). The box a
// wave hits with is MoveHitBoxRenderer's.
namespace WaveRenderer
{
    // The upright box around the footprint of a wave that goes towards `dir`, raised by
    // its z: no rectangle can be drawn turned, and this is a placeholder.
    engine::FloatRect rectOf(engine::Vec2f centre, engine::Vec2f dir, const WaveShape &shape, float z);

    void submit(engine::RenderSystem &renderSystem, const engine::Registry &registry);
}

} // namespace pokemon_rpg
