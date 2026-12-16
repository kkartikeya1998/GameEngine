#pragma once

#include <cstdint>
#include <random>

namespace pokemon_rpg
{
// ---------------------------------------------------------------------------
// Random — the game's seeded random source (std::mt19937). Owned by
// PokemonGame, seeded from GameConfig::seed, and passed by reference
// (GameContext::random, or an explicit argument to free-function systems).
// Not copyable: a copy would silently fork the sequence.
//
// The same seed gives the same sequence for a given standard library
// (std::uniform_int_distribution is implementation-defined across vendors).
// ---------------------------------------------------------------------------
class Random
{
public:
    explicit Random(std::uint32_t seed) : engine_(seed) {}

    Random(const Random &) = delete;
    Random &operator=(const Random &) = delete;

    // Uniform integer in [lo, hi], both inclusive. Returns lo if hi <= lo.
    int range(int lo, int hi)
    {
        if (hi <= lo)
            return lo;
        return std::uniform_int_distribution<int>(lo, hi)(engine_);
    }

    // True with probability 1 / in ("one chance in `in`"). Always true for in <= 1.
    bool chance(int in)
    {
        if (in <= 1)
            return true;
        return range(0, in - 1) == 0;
    }

private:
    std::mt19937 engine_;
};

} // namespace pokemon_rpg
