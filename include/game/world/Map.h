#pragma once

#include <vector>

#include "game/world/Tile.h"
#include "engine/math/AABB.h"

class Map
{
private:
    std::vector<Tile> tiles;

    int width{0};
    int height{0};
    float tileSize{0.f}; // world pixels per tile (GameConfig::tileSize)

    std::size_t index(int x, int y) const;

public:
    Map() = delete;
    // Throws std::invalid_argument unless width, height and tileSize are positive.
    Map(int width, int height, float tileSize);

    int getHeight() const { return height; }
    int getWidth() const { return width; }
    float getTileSize() const { return tileSize; }

    Tile &tile_at(int x, int y);
    const Tile &tile_at(int x, int y) const;
    void set_tile(int x, int y, Tile tile);

    // The box lies wholly inside the map, in world pixels (touching the far
    // edges counts). isPassable asserts (via tile_at) on boxes that fail this.
    bool inBounds(const AABB &box) const;
    bool isWalkable(const AABB &box) const;
    bool isPassable(const AABB &box, Traversal allowedModes) const;
};