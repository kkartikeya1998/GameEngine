#pragma once

#include <string>

#include "engine/assets/ValidationContext.h"
#include "engine/render/Color.h"
#include "external/json.hpp"

namespace flappy
{
// ---------------------------------------------------------------------------
// FlappyTuning — every gameplay number and colour, loaded from content
// (section "FlappyTuning", entry "default", in tuning.json). Every key is
// optional; a missing key keeps the default below. Speeds are pixels per
// second, accelerations pixels per second squared, distances pixels.
// ---------------------------------------------------------------------------
struct FlappyTuning
{
    static constexpr const char *Section = "FlappyTuning";
    static constexpr const char *DefaultId = "default";

    // Bird
    float gravity = 1800.f;
    float flapSpeed = 560.f;     // upward speed a flap sets
    float maxFallSpeed = 900.f;
    float birdX = 140.f;         // horizontal centre of the bird
    float birdSize = 34.f;       // the bird is a square

    // Pipes
    float pipeWidth = 80.f;
    float pipeSpacing = 280.f;   // horizontal distance between pipe pairs
    float gapMargin = 60.f;      // min distance of a gap from the ceiling and the ground
    float groundHeight = 80.f;

    // Difficulty: every rampEvery points is one level. Each level shrinks
    // the gap by gapStep and speeds the scroll up by speedStep, clamped to
    // gapMin / speedMax.
    float gapStart = 200.f;
    float gapMin = 130.f;
    float speedStart = 180.f;
    float speedMax = 320.f;
    int rampEvery = 5;
    float gapStep = 10.f;
    float speedStep = 20.f;

    // Colours ([r, g, b] or [r, g, b, a] in JSON)
    engine::Color sky{112, 197, 206};
    engine::Color ground{222, 216, 149};
    engine::Color pipe{94, 168, 62};
    engine::Color bird{245, 196, 40};
    engine::Color text{255, 255, 255};

    // Throws (nlohmann::json errors or std::runtime_error) on a wrong type.
    static FlappyTuning fromJson(const std::string &id, const nlohmann::json &entry);
    // Sizes and speeds > 0, min <= start, rampEvery >= 1, the gap fits the bird.
    static void validate(const FlappyTuning &tuning, engine::ValidationContext &ctx);
};

} // namespace flappy
