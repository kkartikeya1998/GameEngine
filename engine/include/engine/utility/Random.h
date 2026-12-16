#pragma once

#include <cstdint>
#include <random>

namespace engine
{
/// @file
/// Random — a seeded random source for a game (restructure §4.3).

/// A seeded random source (std::mt19937). Each game owns one, seeds it by its
/// own policy, and passes it by reference to the code that draws from it.
/// Not copyable: a copy would silently fork the sequence.
///
/// The same seed gives the same sequence for a given standard library (the
/// distributions are implementation-defined across vendors).
class Random
{
public:
    explicit Random(std::uint32_t seed) : engine_(seed) {}

    Random(const Random &) = delete;
    Random &operator=(const Random &) = delete;

    /// Uniform integer in [lo, hi], both inclusive. Returns lo, drawing
    /// nothing, if hi <= lo.
    int range(int lo, int hi)
    {
        if (hi <= lo)
            return lo;
        return std::uniform_int_distribution<int>(lo, hi)(engine_);
    }

    /// True with probability 1 / in ("one chance in `in`"). Always true,
    /// drawing nothing, for in <= 1.
    bool chance(int in)
    {
        if (in <= 1)
            return true;
        return range(0, in - 1) == 0;
    }

    /// Uniform float in [lo, hi) (hi itself can come out by rounding, LWG 2524).
    /// Returns lo, drawing nothing, if hi <= lo.
    float uniform(float lo, float hi)
    {
        if (hi <= lo)
            return lo;
        return std::uniform_real_distribution<float>(lo, hi)(engine_);
    }

private:
    std::mt19937 engine_;
};

} // namespace engine
