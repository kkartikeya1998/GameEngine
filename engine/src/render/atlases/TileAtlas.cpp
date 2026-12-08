#include "engine/render/atlases/TileAtlas.h"

TileAtlas::TileAtlas(ResourceCache& resources,
                     const std::filesystem::path& spritesheet_path,
                     const ComponentAssetRepository<RenderAssetMetadata>& renderRepository)
    : Atlas(resources, spritesheet_path)
    , renderRepository_(renderRepository)
{
}

Result<SpriteRegion, AssetError> TileAtlas::getTileSprite(const std::string& typeName) const
{
    LOG_TRACE("Fetching tile: " + typeName);
    return regionFromRepository(renderRepository_, typeName, typeName);
}