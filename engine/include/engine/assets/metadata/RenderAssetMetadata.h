#pragma once
#include "engine/assets/metadata/AssetMetadataName.h"
#include "engine/assets/ValidationContext.h"
#include <string>
#include "engine/math/Rect.h"
#include "external/json.hpp"

struct RenderData
{
    std::string name;

    std::string texturePath;

    IntRect textureRect;

    int sourceTileSize = 32;
    float renderScale = 1.0f;
    
    // Scale that maps a source tile of sourceTileSizePx onto a world tile
    // of worldTileSizePx (EngineConfig::tileSize).
    static float autoScale(int sourceTileSizePx, int worldTileSizePx)
    {
        return sourceTileSizePx > 0
                   ? static_cast<float>(worldTileSizePx) / static_cast<float>(sourceTileSizePx)
                   : 1.0f;
    }
};

struct RenderAssetMetadata : public AssetMetadataName
{
    RenderData RenderData;

    // worldTileSize (EngineConfig::tileSize) is the default "tile_size" and
    // the basis for the default "scale" when the entry omits them.
    static RenderAssetMetadata fromJson(const std::string &id, const nlohmann::json &entry, int worldTileSize);

    // Sizes: w, h >= 0 (0 is used by animated entities), tile_size and scale > 0.
    static void validate(const RenderAssetMetadata &meta, ValidationContext &ctx);
};