#pragma once

#include <optional>
#include <vector>

#include "game/world/SpawnPoint.h"
#include "game/world/Tile.h"
#include "engine/math/AABB.h"

class Map
{
private:
    std::vector<Tile> tiles;

    int width{0};
    int height{0};
    float tileSize{0.f}; // world pixels per tile (GameConfig::tileSize)
    std::optional<SpawnPoint> spawn_; // the map JSON's "spawn", if any

    std::size_t index(int x, int y) const;

public:
    Map() = delete;
    // Throws std::invalid_argument unless width, height and tileSize are positive.
    Map(int width, int height, float tileSize);

    int getHeight() const { return height; }
    int getWidth() const { return width; }
    float getTileSize() const { return tileSize; }

    // The player spawn the map names (MapLoader reads "spawn"), if any.
    const std::optional<SpawnPoint> &spawn() const { return spawn_; }
    void setSpawn(std::optional<SpawnPoint> spawn) { spawn_ = spawn; }

    Tile &tile_at(int x, int y);
    const Tile &tile_at(int x, int y) const;
    void set_tile(int x, int y, Tile tile);

    // The box lies wholly inside the map, in world pixels (touching the far
    // edges counts). isPassable asserts (via tile_at) on boxes that fail this.
    bool inBounds(const AABB &box) const;
    bool isWalkable(const AABB &box) const;
    bool isPassable(const AABB &box, Traversal allowedModes) const;
};