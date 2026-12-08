#include "game/world/Map.h"
#include "engine/utility/Assert.h"

#include <stdexcept>
#include <utility>

Map::Map(int width, int height, float tileSize)
    : width(width)
    , height(height)
    , tileSize(tileSize)
{
    if (width <= 0 || height <= 0) {
        throw std::invalid_argument("Map dimensions must be positive");
    }
    if (!(tileSize > 0.f)) {
        throw std::invalid_argument("Map tile size must be positive");
    }
    tiles.resize(static_cast<std::size_t>(width * height));
}

std::size_t Map::index(int x, int y) const {
    ENGINE_ASSERT(x >= 0 && x < width && y >= 0 && y < height);
    return static_cast<std::size_t>(y * width + x);
}

Tile& Map::tile_at(int x, int y) {
    return tiles[index(x, y)];
}

const Tile& Map::tile_at(int x, int y) const {
    return tiles[index(x, y)];
}

void Map::set_tile(int x, int y, Tile tile) {
    tiles[index(x, y)] = Tile(std::move(tile));
}

bool Map::inBounds(const AABB& box) const {
    return box.x >= 0.f && box.y >= 0.f &&
           box.x + box.width <= width * tileSize &&
           box.y + box.height <= height * tileSize;
}

bool Map::isWalkable(const AABB& box) const {
    return isPassable(box, Traversal::Walking);
}

bool Map::isPassable(const AABB& box, Traversal allowedModes) const {
    int startX = static_cast<int>(static_cast<int>(box.x) / tileSize);
    int startY = static_cast<int>(static_cast<int>(box.y) / tileSize);
    int endX = static_cast<int>(static_cast<int>(box.x + box.width - 0.01f) / tileSize);
    int endY = static_cast<int>(static_cast<int>(box.y + box.height - 0.01f) / tileSize);

    for (int y = startY; y <= endY; ++y) {
        for (int x = startX; x <= endX; ++x) {
            const Tile& t = tile_at(x, y);

            if (t.getTerrain() == TerrainType::Wall)
                return false; // walls block every mode, including flight

            if (t.getTerrain() == TerrainType::Water) {
                if (!any(allowedModes & (Traversal::Surfing | Traversal::Flying)))
                    return false;
                continue;
            }

            if (!any(t.getMovementFlags() & allowedModes))
                return false;
        }
    }
    return true;
}