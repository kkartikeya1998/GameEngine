#include "pokemon_rpg/content/metadata/Tileset.h"

#include <charconv>
#include <cstddef>
#include <format>
#include <map>
#include <optional>

#include "engine/assets/metadata/ImageScale.h"

namespace pokemon_rpg
{
using engine::IAssetResolver;
using engine::imageScale;
using engine::IntRect;
using engine::JsonReader;

namespace
{
    // The tile number `key` stands for, if it is written the plain way ("12",
    // not "012" or "+12": two spellings could name the same tile).
    std::optional<int> tileNumber(const std::string &key)
    {
        int number = 0;
        const auto [end, error] = std::from_chars(key.data(), key.data() + key.size(), number);
        if (error != std::errc{} || end != key.data() + key.size() || std::to_string(number) != key)
            return std::nullopt;
        return number;
    }
}

Tileset Tileset::read(JsonReader &in, const IAssetResolver &resolver, int tileSize)
{
    Tileset tileset;
    const std::string image = in.required<std::string>("image");
    const int pixelsPerTile = in.required<int>("pixelsPerTile");
    const int columns = in.required<int>("columns");
    const int count = in.required<int>("count");

    std::map<std::string, TerrainType> terrains;
    JsonReader tiles = in.child("tiles");
    for (const std::string &key : tiles.keys())
    {
        JsonReader tile = tiles.child(key);
        terrains[key] = tile.oneOf<TerrainType>(
            "terrain", {{"ground", TerrainType::Ground}, {"wall", TerrainType::Wall}, {"water", TerrainType::Water}});
        tile.finish();
    }
    if (!in.ok())
        return tileset; // some values are placeholders; checking them would report nonsense

    if (const std::optional<std::string> problem = resolver.check(image))
        in.error("image", *problem);
    tileset.imagePath = resolver.resolve(image).generic_string();

    if (pixelsPerTile <= 0)
        in.error("pixelsPerTile", "must be > 0");
    if (columns <= 0)
        in.error("columns", "must be > 0");
    if (count <= 0)
        in.error("count", "must be > 0");
    if (!in.ok())
        return tileset;

    tileset.scale = imageScale(pixelsPerTile, tileSize);
    for (int i = 0; i < count; ++i)
        tileset.tiles.push_back(Tile{IntRect{{i % columns * pixelsPerTile, i / columns * pixelsPerTile},
                                             {pixelsPerTile, pixelsPerTile}}});

    for (const auto &[key, terrain] : terrains)
    {
        const std::optional<int> number = tileNumber(key);
        if (!number || *number < 0 || *number >= count)
            tiles.error(key, std::format("not a tile number from 0 to {}", count - 1));
        else
            tileset.tiles[static_cast<std::size_t>(*number)].terrain = terrain;
    }
    return tileset;
}

} // namespace pokemon_rpg
