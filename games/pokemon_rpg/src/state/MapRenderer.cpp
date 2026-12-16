#include "pokemon_rpg/state/MapRenderer.h"

#include "engine/render/RenderSystem.h"
#include "engine/resources/ResourceCache.h"
#include "pokemon_rpg/world/Map.h"

namespace pokemon_rpg
{
using engine::RenderLayer;
using engine::RenderSystem;
using engine::ResourceCache;
using engine::TextureHandle;
using engine::TileDrawInfo;
namespace Culling = engine::Culling;

void MapRenderer::submitTiles(RenderSystem &renderSystem, ResourceCache &resources, const Map &map,
                              const Culling::TileRange &range)
{
    float z = 0.f; // the layer's number: later layers draw over earlier ones
    for (const TileLayer &layer : map.layers())
    {
        const TextureHandle texture = resources.texture(layer.tileset.imagePath); // one lookup per layer, not per tile
        for (int y = range.y0; y < range.y1; ++y)
            for (int x = range.x0; x < range.x1; ++x)
                if (const Tileset::Tile *tile = map.tileOf(layer, x, y))
                    renderSystem.submitTile(
                        x, y, TileDrawInfo{texture, tile->rect, layer.tileset.scale, RenderLayer::Terrain, z});
        z += 1.f;
    }
}

} // namespace pokemon_rpg
