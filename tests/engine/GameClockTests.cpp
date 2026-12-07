// Characterization tests for GameClock (engine/time/GameClock.h).
#include <doctest/doctest.h>

#include "engine/time/GameClock.h"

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

    TEST_CASE("deltas above 0.25 s are clamped to 0.25 s; smaller deltas pass through")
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

    TEST_CASE("fixed steps: the accumulator yields whole steps and the remainder sets the interpolation alpha")
    {
        GameClock clock(10.0); // 0.1 s step
        clock.BeginFrame(0.25);

        int steps = 0;
        while (clock.ShouldRunFixedUpdate())
        {
            clock.ConsumeFixedStep();
            ++steps;
        }
        clock.EndFrame();

        CHECK(steps == 2);
        CHECK(clock.FixedFrameNumber() == 2);
        CHECK(clock.InterpolationAlpha() == doctest::Approx(0.5));
    }

    TEST_CASE("the scaled delta feeds the fixed-step accumulator (time scale 0 runs no fixed steps)")
    {
        GameClock clock(10.0);
        clock.SetTimeScale(0.0);
        clock.BeginFrame(0.25);

        CHECK_FALSE(clock.ShouldRunFixedUpdate());
        CHECK(clock.TotalTime() == 0.0);
        CHECK(clock.FrameNumber() == 1);
    }
}
