#pragma once

#include <cstdint>
#include <random>

namespace flappy
{
// ---------------------------------------------------------------------------
// Random — Flappy's seeded random source (std::mt19937). Owned by the app and
// passed by reference to the systems that need it. Not copyable: a copy would
// silently fork the sequence. (The RPG has its own in game/core; the engine
// has none.)
// ---------------------------------------------------------------------------
class Random
{
public:
    explicit Random(std::uint32_t seed) : engine_(seed) {}

    Random(const Random &) = delete;
    Random &operator=(const Random &) = delete;

    // Uniform in [lo, hi]. Returns lo if hi <= lo.
    float uniform(float lo, float hi)
    {
        if (hi <= lo)
            return lo;
        return std::uniform_real_distribution<float>(lo, hi)(engine_);
    }

private:
    std::mt19937 engine_;
};

} // namespace flappy
