#include "engine/assets/metadata/RenderAssetMetadata.h"

RenderAssetMetadata RenderAssetMetadata::fromJson(const std::string &id, const nlohmann::json &entry, int worldTileSize)
{
    RenderAssetMetadata meta;
    meta.name = id;

    meta.RenderData.texturePath = entry.value("texture", "");
    meta.RenderData.sourceTileSize = entry.value("tile_size", worldTileSize);
    meta.RenderData.renderScale = entry.value("scale", RenderData::autoScale(meta.RenderData.sourceTileSize, worldTileSize));
    meta.RenderData.textureRect = sf::IntRect{
        {entry.value("x", 0), entry.value("y", 0)},
        {entry.value("w", 0), entry.value("h", 0)}};

    return meta;
}