#pragma once
#include "engine/render/Culling.h"

class Map;
namespace engine { class RenderSystem; }
namespace engine { class ResourceCache; }

namespace MapRenderer
{
    // Submits the map's tiles in `range` (inside the map), layer by layer in
    // the map's order, below every entity of the default layer.
    void submitTiles(engine::RenderSystem &renderSystem, engine::ResourceCache &resources, const Map &map,
                     const engine::Culling::TileRange &range);
}
