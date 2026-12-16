#pragma once

#include "pokemon_rpg/core/TerrainType.h"
#include "pokemon_rpg/world/Traversal.h"

namespace pokemon_rpg
{
// The rules of one map cell. What it looks like is in the map's layers.
class Tile
{
public:
    TerrainType getTerrain() const { return terrain_; }
    void setTerrain(TerrainType terrain) { terrain_ = terrain; }

    Traversal getMovementFlags() const { return movementFlags_; }
    void setMovementFlags(Traversal flags) { movementFlags_ = flags; }

private:
    TerrainType terrain_ = TerrainType::Ground;    // defaults to walkable
    Traversal movementFlags_ = Traversal::Walking; // default preserves original walk-only behavior
};

} // namespace pokemon_rpg
