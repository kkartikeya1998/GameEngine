#pragma once

#include "engine/render/atlases/Atlas.h"
#include "engine/assets/repositories/ComponentAssetRepository.h"
#include "engine/assets/metadata/RenderAssetMetadata.h"
#include <string>

// Unused since RenderSystem::submitTile takes a texture and a rectangle (A05).
// Deleted with the Render section (A09).
class TileAtlas : public Atlas {
public:
    TileAtlas(ResourceCache& resources,
              const std::filesystem::path& spritesheet_path,
              const ComponentAssetRepository<RenderAssetMetadata>& renderRepository);

    // Recoverable: an unresolvable typeName is content data (a bad map
    // tile id), not an engine invariant, and this is called once per
    // visible tile every frame.
    Result<SpriteRegion, AssetError> getTileSprite(const std::string& typeName) const;

private:
    const ComponentAssetRepository<RenderAssetMetadata>& renderRepository_;
};