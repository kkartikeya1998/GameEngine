#pragma once
#include "engine/render/Culling.h"

namespace engine { class RenderSystem; }
namespace engine { class ResourceCache; }

namespace pokemon_rpg
{
class Map;

namespace MapRenderer
{
    // Submits the map's tiles in `range` (inside the map), layer by layer in
    // the map's order, below every entity of the default layer.
    void submitTiles(engine::RenderSystem &renderSystem, engine::ResourceCache &resources, const Map &map,
                     const engine::Culling::TileRange &range);
}

} // namespace pokemon_rpg
