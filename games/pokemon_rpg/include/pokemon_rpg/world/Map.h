#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "pokemon_rpg/world/Tile.h"
#include "engine/math/AABB.h"
#include "engine/utility/Result.h"
#include "pokemon_rpg/content/metadata/Tileset.h"

namespace pokemon_rpg
{
// One picture layer of a map.
struct TileLayer
{
    static constexpr int kEmpty = -1;

    std::string name;
    Tileset tileset;        // a copy, so the map doesn't depend on where it came from
    std::vector<int> cells; // row by row: an index into tileset.tiles, or kEmpty
};

// ---------------------------------------------------------------------------
// Map — the grid: one Tile (terrain, traversal) per cell, and the layers that
// are drawn there, bottom first.
// ---------------------------------------------------------------------------
class Map
{
private:
    std::vector<Tile> tiles;
    std::vector<TileLayer> layers_;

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

    // Puts `layer` on top. A cell gets the strongest terrain of all its layers:
    // wall, then water, then ground. On failure the map is unchanged and the
    // error lists every bad cell.
    engine::Result<void, std::vector<std::string>> addLayer(TileLayer layer);
    const std::vector<TileLayer> &layers() const { return layers_; }
    // What `layer`, one of layers(), shows at (x, y). Null where it is empty.
    const Tileset::Tile *tileOf(const TileLayer &layer, int x, int y) const;

    // The box lies wholly inside the map, in world pixels (touching the far
    // edges counts). isPassable asserts (via tile_at) on boxes that fail this.
    bool inBounds(const engine::AABB &box) const;
    bool isWalkable(const engine::AABB &box) const;
    bool isPassable(const engine::AABB &box, Traversal allowedModes) const;
};

} // namespace pokemon_rpg
