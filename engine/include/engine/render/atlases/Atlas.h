#pragma once

#include <string>
#include <filesystem>

#include "engine/utility/Result.h"
#include "engine/assets/AssetError.h"
#include "engine/math/Rect.h"
#include "engine/resources/ResourceHandles.h"

class ResourceCache;

// ---------------------------------------------------------------------------
// SpriteRegion — a sub-rectangle within the atlas's texture, plus the source
// tile size for scaling. Returned by every concrete atlas's sprite lookup.

// ---------------------------------------------------------------------------
struct SpriteRegion {
    IntRect subrect;
    int sourceTileSize = 0; // always set from RenderData by regionFromRepository
};

// ---------------------------------------------------------------------------
// Atlas — fetches the render metadata from repositories. The sheet's
// texture is owned by the ResourceCache; the atlas keeps its handle.
// ---------------------------------------------------------------------------
class Atlas {
public:
    // Throws AssetLoadException if the sheet doesn't load: every tile drawn
    // through the atlas depends on it.
    Atlas(ResourceCache& resources, const std::filesystem::path& spritesheet_path);
    virtual ~Atlas() = default;

    TextureHandle texture() const { return texture_; }

protected:
    // Shared lookup-and-build logic for single-texture, repository-backed
    // atlases. Repository must expose: const Metadata* find(const KeyT&) const
    // Metadata must expose: RenderData.textureRect (IntRect), RenderData.sourceTileSize
    //
    // Returns Result rather than throwing: this is reachable from
    // TileAtlas::getTileSprite, which RenderSystem::submitTile calls once
    // per visible tile, every frame. A single unresolvable name here is
    // recoverable content data, not grounds to take the whole frame (and
    // via the old uncaught-throw path, the whole session) down.
    template <typename Repository, typename KeyT>
    Result<SpriteRegion, AssetError> regionFromRepository(const Repository& repo,
                                       const KeyT& key,
                                       const std::string& notFoundLabel) const
    {
        const auto* meta = repo.find(key);
        if (!meta) {
            return Result<SpriteRegion, AssetError>::Err(
                AssetError{AssetErrorCode::UnknownId, notFoundLabel, "no render metadata found for this key"});
        }

        SpriteRegion region;
        region.subrect = meta->RenderData.textureRect;
        region.sourceTileSize = meta->RenderData.sourceTileSize;

        return Result<SpriteRegion, AssetError>::Ok(std::move(region));
    }

private:
    TextureHandle texture_;
};