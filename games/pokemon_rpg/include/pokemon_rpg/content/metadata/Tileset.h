#pragma once
#include <string>
#include <vector>
#include "engine/assets/IAssetResolver.h"
#include "engine/assets/JsonReader.h"
#include "engine/math/Rect.h"
#include "pokemon_rpg/core/TerrainType.h"

namespace pokemon_rpg
{
// ---------------------------------------------------------------------------
// Tileset — one image cut into a uniform grid ("tilesets/<id>.tileset.json"):
//   { "image": "assets://...", "pixelsPerTile": 256, "columns": 9, "count": 63,
//     "tiles": { "12": { "terrain": "wall" } } }
// Tiles are numbered from 0, row by row. "tiles" lists only those that aren't
// plain ground.
// ---------------------------------------------------------------------------
struct Tileset
{
    struct Tile
    {
        engine::IntRect rect; // in the image
        TerrainType terrain = TerrainType::Ground;
    };

    std::string imagePath; // resolved file path
    float scale = 1.f;     // world pixels per image pixel (D43)
    std::vector<Tile> tiles;

    // tileSize is EngineConfig::tileSize.
    static Tileset read(engine::JsonReader &in, const engine::IAssetResolver &resolver, int tileSize);
};

} // namespace pokemon_rpg
