#pragma once

#include <cstdint>
#include <string>

namespace flappy
{
// ---------------------------------------------------------------------------
// Playfield — the world area in pixels. World space equals screen space: the
// view is fixed on it (no camera follow). y grows downward; the ground's top
// edge is at height - FlappyTuning::groundHeight.
// ---------------------------------------------------------------------------
struct Playfield
{
    float width = 480.f;
    float height = 720.f;
};

// ---------------------------------------------------------------------------
// FlappyConfig — code-side startup settings: the window and where content
// lives. Gameplay numbers are content (FlappyTuning), not here.
// ---------------------------------------------------------------------------
struct FlappyConfig
{
    std::string windowTitle = "Blockwing";
    Playfield playfield;           // the window is the playfield's size
    unsigned int frameRateLimit = 60;
    double fixedHz = 120.0;        // bird physics steps per second
    std::uint32_t seed = 0;        // set by the app (std::random_device) unless a test fixes it

    std::string tuningFile = "assets://tuning.json";
    std::string uiFont = "assets://fonts/Pixfay.otf";
    std::string bestScoreFile = "flappy_best.txt"; // next to the executable
};

} // namespace flappy
