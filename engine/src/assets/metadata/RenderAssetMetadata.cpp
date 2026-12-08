#include "engine/assets/metadata/RenderAssetMetadata.h"

#include <format>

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

void RenderAssetMetadata::validate(const RenderAssetMetadata &meta, ValidationContext &ctx)
{
    const auto &data = meta.RenderData; // the member hides the type name here
    if (data.textureRect.size.x < 0 || data.textureRect.size.y < 0)
        ctx.error(std::format("w and h must be >= 0 (got {}x{})", data.textureRect.size.x, data.textureRect.size.y));
    if (data.sourceTileSize <= 0)
        ctx.error(std::format("tile_size must be > 0 (got {})", data.sourceTileSize));
    if (!(data.renderScale > 0.f)) // also rejects NaN
        ctx.error(std::format("scale must be > 0 (got {})", data.renderScale));
}
