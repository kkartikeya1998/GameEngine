#pragma once

namespace pokemon_rpg
{
struct EvolutionConfig;

// ---------------------------------------------------------------------------
// EvolutionTimeline — what the evolution animation shows `t` seconds in
// (docs/06_exp_evo ARCHITECTURE §5.4). Pure.
//
//   white  0 ─fadeIn─▶ 1 ═══ swaps ═══ 1 ─hold─ 1 ─fadeOut─▶ 0
//   form   old           alternating,    new      new
//                        the last new
//
// The swap phase is `swaps` intervals, the first `firstInterval` s and each
// next `speedUp` times the one before. The intervals alternate between the
// forms and the last shows the new one, so with an odd count the first shows
// the new form (as many changes as swaps), with an even count the old one.
// ---------------------------------------------------------------------------
namespace EvolutionTimeline
{
    struct Frame
    {
        float white = 0.f;    // SpriteFlashComponent::white
        bool evolved = false; // the new form shows
        bool done = false;    // t is at or past duration(): white 0, the new form
    };

    // The whole animation's length in seconds.
    float duration(const EvolutionConfig &config);

    // The frame at `t` seconds (a negative t is 0).
    Frame at(const EvolutionConfig &config, float t);
}

} // namespace pokemon_rpg
