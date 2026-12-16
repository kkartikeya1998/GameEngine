// Tests for GameClock and FrameTime (engine/time/GameClock.h): clamping, time scale, fixed steps (D4).
#include <doctest/doctest.h>

#include <limits>

#include "engine/time/GameClock.h"

namespace engine
{
TEST_SUITE("GameClock")
{
    TEST_CASE("a new clock starts at frame 0, scale 1, with the fixed step from fixedHz")
    {
        GameClock clock;
        CHECK(clock.FrameNumber() == 0);
        CHECK(clock.FixedFrameNumber() == 0);
        CHECK(clock.TimeScale() == 1.0);
        CHECK(clock.TotalTime() == 0.0);
        CHECK(clock.FixedDeltaTime() == doctest::Approx(1.0 / 60.0));

        GameClock tenHz(10.0);
        CHECK(tenHz.FixedDeltaTime() == doctest::Approx(0.1));
    }

    TEST_CASE("BeginFrame increments the frame counter and accumulates total time")
    {
        GameClock clock;
        clock.BeginFrame(0.01);
        clock.BeginFrame(0.02);
        clock.BeginFrame(0.03);

        CHECK(clock.FrameNumber() == 3);
        CHECK(clock.DeltaTime() == doctest::Approx(0.03));
        CHECK(clock.UnscaledDeltaTime() == doctest::Approx(0.03));
        CHECK(clock.TotalTime() == doctest::Approx(0.06));
    }

    TEST_CASE("deltas above 0.25 s are clamped to 0.25 s, smaller deltas pass through")
    {
        GameClock clock;

        clock.BeginFrame(5.0);
        CHECK(clock.UnscaledDeltaTime() == doctest::Approx(0.25));
        CHECK(clock.DeltaTime() == doctest::Approx(0.25));

        clock.BeginFrame(0.25);
        CHECK(clock.UnscaledDeltaTime() == doctest::Approx(0.25));

        clock.BeginFrame(0.1);
        CHECK(clock.UnscaledDeltaTime() == doctest::Approx(0.1));

        CHECK(clock.TotalTime() == doctest::Approx(0.6));
    }

    TEST_CASE("time scale applies to DeltaTime and TotalTime but not UnscaledDeltaTime")
    {
        GameClock clock;
        clock.SetTimeScale(0.5);
        clock.BeginFrame(0.1);

        CHECK(clock.TimeScale() == 0.5);
        CHECK(clock.UnscaledDeltaTime() == doctest::Approx(0.1));
        CHECK(clock.DeltaTime() == doctest::Approx(0.05));
        CHECK(clock.TotalTime() == doctest::Approx(0.05));
    }

    TEST_CASE("the spike clamp is applied before the time scale")
    {
        GameClock clock;
        clock.SetTimeScale(2.0);
        clock.BeginFrame(1.0);

        CHECK(clock.UnscaledDeltaTime() == doctest::Approx(0.25));
        CHECK(clock.DeltaTime() == doctest::Approx(0.5));
    }

    TEST_CASE("negative and NaN deltas are treated as 0")
    {
        GameClock clock;
        clock.BeginFrame(0.1);

        const FrameTime &negative = clock.BeginFrame(-1.0);
        CHECK(negative.dt == 0.0);
        CHECK(negative.total == doctest::Approx(0.1));

        const FrameTime &nan = clock.BeginFrame(std::numeric_limits<double>::quiet_NaN());
        CHECK(nan.dt == 0.0);
        CHECK(nan.total == doctest::Approx(0.1));
        CHECK(clock.Accumulator() >= 0.0);
    }

    TEST_CASE("BeginFrame returns the FrameTime the accessors report")
    {
        GameClock clock(10.0);
        const FrameTime &ft = clock.BeginFrame(0.25);

        CHECK(&ft == &clock.Frame());
        CHECK(ft.frame == 1);
        CHECK(ft.dt == doctest::Approx(0.25));
        CHECK(ft.total == doctest::Approx(0.25));
        CHECK(ft.fixedDt == doctest::Approx(0.1));
        CHECK(ft.fixedSteps == 2);
        CHECK(ft.alpha == doctest::Approx(0.5));
        CHECK(clock.FixedFrameNumber() == 2);
        CHECK(clock.InterpolationAlpha() == doctest::Approx(0.5));
    }

    TEST_CASE("the defaults are 60 Hz and at most 5 fixed steps per frame")
    {
        GameClock clock;
        CHECK(clock.MaxFixedSteps() == 5);
        CHECK(clock.FixedDeltaTime() == doctest::Approx(1.0 / 60.0));
    }

    TEST_CASE("the scaled delta feeds the fixed-step accumulator (time scale 0 runs no fixed steps)")
    {
        GameClock clock(10.0);
        clock.SetTimeScale(0.0);
        const FrameTime &ft = clock.BeginFrame(0.25);

        CHECK(ft.fixedSteps == 0);
        CHECK(clock.TotalTime() == 0.0);
        CHECK(clock.FrameNumber() == 1);
    }

    TEST_CASE("fixed steps at 30, 60 and 144 fps add up to 60 steps per second")
    {
        struct Case
        {
            double fps;
            int minStepsPerFrame;
            int maxStepsPerFrame;
        };
        for (const Case c : {Case{30.0, 2, 2}, Case{60.0, 0, 2}, Case{144.0, 0, 1}})
        {
            CAPTURE(c.fps);
            GameClock clock; // 60 Hz, cap 5
            const int frames = static_cast<int>(c.fps * 10.0); // 10 seconds
            long totalSteps = 0;
            for (int i = 0; i < frames; ++i)
            {
                const FrameTime &ft = clock.BeginFrame(1.0 / c.fps);
                CHECK(ft.fixedSteps >= c.minStepsPerFrame);
                CHECK(ft.fixedSteps <= c.maxStepsPerFrame);
                CHECK(ft.alpha >= 0.0);
                CHECK(ft.alpha < 1.0);
                totalSteps += ft.fixedSteps;
            }
            // 600 steps in 10 s; floating-point remainders may leave the last step in the accumulator.
            CHECK(totalSteps >= 599);
            CHECK(totalSteps <= 600);
            CHECK(clock.DroppedFixedSteps() == 0);
        }
    }

    TEST_CASE("the step cap drops the excess whole steps and keeps the sub-step remainder")
    {
        GameClock clock(10.0, 2); // 0.1 s step, at most 2 per frame
        const FrameTime &ft = clock.BeginFrame(0.25); // 2.5 steps due

        CHECK(ft.fixedSteps == 2);
        CHECK(ft.alpha == doctest::Approx(0.5));
        CHECK(clock.DroppedFixedSteps() == 0);

        GameClock slow(60.0, 5);
        const FrameTime &spike = slow.BeginFrame(0.25); // 15 steps due after the spike clamp
        CHECK(spike.fixedSteps == 5);
        CHECK(slow.DroppedFixedSteps() == 10);
        CHECK(slow.Accumulator() < slow.FixedDeltaTime());
        CHECK(spike.alpha >= 0.0);
        CHECK(spike.alpha < 1.0);

        // The next normal frame is not burdened by the dropped steps.
        const FrameTime &next = slow.BeginFrame(1.0 / 60.0);
        CHECK(next.fixedSteps <= 2);
        CHECK(slow.FixedFrameNumber() == static_cast<uint64_t>(5 + next.fixedSteps));
    }

    TEST_CASE("the accumulator never grows without bound, even when every frame is a spike")
    {
        GameClock clock; // 60 Hz, cap 5
        for (int i = 0; i < 10000; ++i)
        {
            const FrameTime &ft = clock.BeginFrame(10.0); // clamped to 0.25 s, 15 steps due
            CHECK(ft.fixedSteps == 5);
            REQUIRE(clock.Accumulator() >= 0.0);
            REQUIRE(clock.Accumulator() < clock.FixedDeltaTime());
        }
        CHECK(clock.FixedFrameNumber() == 50000);
    }
}

} // namespace engine
