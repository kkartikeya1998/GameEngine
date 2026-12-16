#pragma once

namespace flappy
{
struct FlappyTuning;

// The pipe gap and scroll speed for one difficulty level.
struct Difficulty
{
    int level = 0;
    float gap = 0.f;
    float scrollSpeed = 0.f;
};

// Level = score / rampEvery. Each level shrinks the gap by gapStep (down to
// gapMin) and raises the speed by speedStep (up to speedMax).
Difficulty difficultyFor(int score, const FlappyTuning &tuning);

} // namespace flappy
