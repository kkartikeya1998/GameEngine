#pragma once

namespace pokemon_rpg
{
// What a map cell is made of. Walls block every way of moving; water needs
// surfing or flying (Map::isPassable).
enum class TerrainType
{
    Ground,
    Wall,
    Water
};

} // namespace pokemon_rpg
