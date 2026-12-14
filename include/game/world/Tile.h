#pragma once

#include "game/core/TerrainType.h"
#include "game/world/Traversal.h"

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
