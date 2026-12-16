#pragma once

#include <cstdint>

#include "engine/time/FrameTime.h"
#include "engine/utility/Assert.h"

namespace engine
{
// Single authoritative source of timing information for the engine.
// Nothing else should touch the OS clock directly.
//
// Each frame, BeginFrame turns the raw wall-clock delta into a FrameTime:
// the delta is clamped to [0, kMaxFrameTime] and scaled, then added to the
// fixed-step accumulator. Whole fixed steps are taken out of the accumulator,
// at most maxFixedSteps per frame. If more were due, the extra whole steps
// are dropped (the simulation falls behind wall time instead of spiralling),
// and only the sub-step remainder is kept, so the accumulator stays below one
// fixed step after every frame.
class GameClock
{
public:
    static constexpr double kMaxFrameTime = 0.25; // guard against debugger pauses / alt-tab spikes

    explicit GameClock(double fixedHz = 60.0, int maxFixedSteps = 5)
        : maxFixedSteps_(maxFixedSteps)
    {
        ENGINE_ASSERT_MSG(fixedHz > 0.0, "GameClock: fixedHz must be positive");
        ENGINE_ASSERT_MSG(maxFixedSteps >= 1, "GameClock: maxFixedSteps must be at least 1");
        frame_.fixedDt = 1.0 / fixedHz;
    }

    // Called once per frame by Application::Run with the raw wall-clock delta.
    const FrameTime &BeginFrame(double rawDeltaSeconds)
    {
        ++frame_.frame;

        unscaledDeltaTime_ = ClampSpike(rawDeltaSeconds);
        frame_.dt = unscaledDeltaTime_ * timeScale_;
        frame_.total += frame_.dt;

        // The scaled delta feeds the accumulator, so slow motion also slows the
        // fixed simulation. Feed unscaledDeltaTime_ instead if it should not.
        accumulator_ += frame_.dt;

        int steps = 0;
        while (accumulator_ >= frame_.fixedDt && steps < maxFixedSteps_)
        {
            accumulator_ -= frame_.fixedDt;
            ++steps;
        }
        if (accumulator_ >= frame_.fixedDt)
        {
            const auto dropped = static_cast<uint64_t>(accumulator_ / frame_.fixedDt);
            accumulator_ -= static_cast<double>(dropped) * frame_.fixedDt;
            droppedFixedSteps_ += dropped;
            if (accumulator_ >= frame_.fixedDt) // rounding guard: keep alpha below 1
                accumulator_ = 0.0;
        }

        frame_.fixedSteps = steps;
        fixedFrameNumber_ += static_cast<uint64_t>(steps);
        frame_.alpha = accumulator_ / frame_.fixedDt;
        return frame_;
    }

    const FrameTime &Frame() const    { return frame_; }

    uint64_t FrameNumber() const       { return frame_.frame; }
    uint64_t FixedFrameNumber() const  { return fixedFrameNumber_; }
    uint64_t DroppedFixedSteps() const { return droppedFixedSteps_; }
    double DeltaTime() const           { return frame_.dt; }
    double UnscaledDeltaTime() const   { return unscaledDeltaTime_; }
    double TotalTime() const           { return frame_.total; }
    double FixedDeltaTime() const      { return frame_.fixedDt; }
    int MaxFixedSteps() const          { return maxFixedSteps_; }
    double TimeScale() const           { return timeScale_; }
    double InterpolationAlpha() const  { return frame_.alpha; }
    double Accumulator() const         { return accumulator_; }

    void SetTimeScale(double scale) { timeScale_ = scale; }

private:
    // Negative and NaN deltas become 0; spikes are capped at kMaxFrameTime.
    static double ClampSpike(double raw)
    {
        if (!(raw > 0.0))
            return 0.0;
        return raw < kMaxFrameTime ? raw : kMaxFrameTime;
    }

    FrameTime frame_;
    int maxFixedSteps_;
    uint64_t fixedFrameNumber_ = 0;
    uint64_t droppedFixedSteps_ = 0;
    double unscaledDeltaTime_ = 0.0;
    double timeScale_ = 1.0;
    double accumulator_ = 0.0;
};

} // namespace engine
