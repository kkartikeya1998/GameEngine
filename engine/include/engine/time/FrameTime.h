#pragma once

#include <cstdint>

namespace engine
{
// ---------------------------------------------------------------------------
// FrameTime — the one time value a frame hands to states (and, from S11, to
// the system scheduler). Produced by GameClock::BeginFrame once per frame.
//
//   dt          variable delta: spike-clamped to [0, 0.25] s, then time-scaled.
//   fixedDt     length of one fixed step (1 / EngineConfig::fixedHz).
//   fixedSteps  fixed steps to run this frame, at most EngineConfig::maxFixedSteps.
//   alpha       leftover fraction of a fixed step after those steps, in [0, 1),
//               for interpolating between the last two fixed states.
//   total       scaled time since the clock started (sum of dt).
//   frame       frame number, 1 for the first frame.
// ---------------------------------------------------------------------------
struct FrameTime
{
    double dt = 0.0;
    double fixedDt = 0.0;
    int fixedSteps = 0;
    double alpha = 0.0;
    double total = 0.0;
    uint64_t frame = 0;
};

} // namespace engine
