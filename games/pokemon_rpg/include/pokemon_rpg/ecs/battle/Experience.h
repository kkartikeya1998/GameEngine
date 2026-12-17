#pragma once
#include "pokemon_rpg/content/metadata/Species.h"

namespace pokemon_rpg
{
// ---------------------------------------------------------------------------
// Experience — the classic exp curves and the wild yield (docs/06_exp_evo
// ARCHITECTURE §5.1, D65). Pure, integer maths as the formulas are usually
// given. n is the level:
//   fast        4n³/5
//   mediumFast  n³
//   mediumSlow  6n³/5 − 15n² + 100n − 140
//   slow        5n³/4
// Level 1 starts at 0 exp on every curve (mediumSlow's formula is negative
// there), and no curve goes past level 100.
// ---------------------------------------------------------------------------
namespace Experience
{
    inline constexpr int kMaxLevel = 100;

    // The total exp a creature has at the start of `level` (clamped to 1–100).
    constexpr int at(Growth growth, int level)
    {
        if (level <= 1)
            return 0;
        const int n = level > kMaxLevel ? kMaxLevel : level;
        const int cube = n * n * n;
        int total = 0;
        switch (growth)
        {
        case Growth::Fast: total = 4 * cube / 5; break;
        case Growth::MediumFast: total = cube; break;
        case Growth::MediumSlow: total = 6 * cube / 5 - 15 * n * n + 100 * n - 140; break;
        case Growth::Slow: total = 5 * cube / 4; break;
        }
        return total < 0 ? 0 : total;
    }

    // The highest level whose start is at most `exp` (1 for none, 100 at most).
    constexpr int levelFor(Growth growth, int exp)
    {
        int level = 1;
        while (level < kMaxLevel && at(growth, level + 1) <= exp)
            ++level;
        return level;
    }

    // The exp a defeated wild creature of `baseExp` at `level` gives:
    // baseExp · level / 7, at least 1.
    constexpr int yield(int baseExp, int level)
    {
        const int exp = baseExp * level / 7;
        return exp < 1 ? 1 : exp;
    }
}

} // namespace pokemon_rpg
