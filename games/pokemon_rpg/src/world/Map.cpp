#include "pokemon_rpg/world/Map.h"
#include "engine/utility/Assert.h"

#include <format>
#include <stdexcept>
#include <utility>

namespace pokemon_rpg
{
using engine::AABB;
using engine::Result;

namespace {
    TerrainType stronger(TerrainType a, TerrainType b) {
        for (const TerrainType terrain : {TerrainType::Wall, TerrainType::Water}) {
            if (a == terrain || b == terrain)
                return terrain;
        }
        return TerrainType::Ground;
    }
}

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

Result<void, std::vector<std::string>> Map::addLayer(TileLayer layer) {
    using AddResult = Result<void, std::vector<std::string>>;

    if (layer.cells.size() != tiles.size())
        return AddResult::Err({std::format("has {} tiles, a {}x{} map needs {}", layer.cells.size(), width, height,
                                           tiles.size())});

    std::vector<std::string> errors;
    const int count = static_cast<int>(layer.tileset.tiles.size());
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const int cell = layer.cells[index(x, y)];
            if (cell != TileLayer::kEmpty && (cell < 0 || cell >= count))
                errors.push_back(std::format("tile ({}, {}): {} is out of range, the tileset has {} tiles", x, y, cell,
                                             count));
        }
    }
    if (!errors.empty())
        return AddResult::Err(std::move(errors));

    layers_.push_back(std::move(layer));
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            if (const Tileset::Tile *shown = tileOf(layers_.back(), x, y))
                tile_at(x, y).setTerrain(stronger(tile_at(x, y).getTerrain(), shown->terrain));
        }
    }
    return AddResult::Ok();
}

const Tileset::Tile *Map::tileOf(const TileLayer &layer, int x, int y) const {
    const int cell = layer.cells[index(x, y)];
    return cell == TileLayer::kEmpty ? nullptr : &layer.tileset.tiles[static_cast<std::size_t>(cell)];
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

} // namespace pokemon_rpg
