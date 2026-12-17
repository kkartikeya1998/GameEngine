#pragma once

#include <limits>

namespace pokemon_rpg
{
// What an entity would stand on (docs/10_height, D79, D86): the highest top under
// its feet, or the map's ground. z is world px above the map's ground. depth is
// the draw depth of the thing whose top it is (its sprite's, H04), so whoever
// stands on it can be drawn in front of it; the ground has none (-inf).
struct Floor
{
    float z = 0.f;
    float depth = -std::numeric_limits<float>::infinity();
};

} // namespace pokemon_rpg
