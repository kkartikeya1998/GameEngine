#pragma once

namespace engine { class AssetDatabase; }
namespace engine { class Registry; }

namespace pokemon_rpg
{
// ---------------------------------------------------------------------------
// MoveEffectSystem — gives what a move throws its art: every WaveComponent whose
// move names a "travel" effect (MoveEffects) gets that set's clip "travel" as its
// sprite, turned towards where it goes (poseTowards), once. WaveSystem knows
// nothing of it. One whose move has no effect stays without a sprite.
// Runs before the engine's AnimationSystem, which plays the clip.
// ---------------------------------------------------------------------------
namespace MoveEffectSystem
{
    void update(engine::Registry &registry, const engine::AssetDatabase &assets);
}

} // namespace pokemon_rpg
