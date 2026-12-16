// difficultyFor (flappy/domain): the ramp per level and its clamps.
#include <doctest/doctest.h>

#include "flappy/content/FlappyTuning.h"
#include "flappy/domain/Difficulty.h"

namespace flappy
{
TEST_SUITE("Difficulty")
{
    TEST_CASE("level = score / rampEvery: gap shrinks and speed rises per level, within the limits")
    {
        FlappyTuning t;
        t.rampEvery = 5;
        t.gapStart = 200.f;
        t.gapMin = 170.f;
        t.gapStep = 10.f;
        t.speedStart = 100.f;
        t.speedMax = 150.f;
        t.speedStep = 20.f;

        const Difficulty d0 = difficultyFor(0, t);
        CHECK(d0.level == 0);
        CHECK(d0.gap == doctest::Approx(200.f));
        CHECK(d0.scrollSpeed == doctest::Approx(100.f));

        CHECK(difficultyFor(4, t).level == 0);

        const Difficulty d1 = difficultyFor(5, t);
        CHECK(d1.level == 1);
        CHECK(d1.gap == doctest::Approx(190.f));
        CHECK(d1.scrollSpeed == doctest::Approx(120.f));

        const Difficulty far = difficultyFor(500, t);
        CHECK(far.gap == doctest::Approx(170.f));
        CHECK(far.scrollSpeed == doctest::Approx(150.f));
    }

    TEST_CASE("a negative score is level 0")
    {
        CHECK(difficultyFor(-3, FlappyTuning{}).level == 0);
    }
}

} // namespace flappy
