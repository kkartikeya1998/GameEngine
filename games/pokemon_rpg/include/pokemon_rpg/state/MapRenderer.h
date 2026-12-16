#pragma once
#include "engine/render/Culling.h"

class Map;
class RenderSystem;
class ResourceCache;

namespace MapRenderer
{
    // Submits the map's tiles in `range` (inside the map), layer by layer in
    // the map's order, below every entity of the default layer.
    void submitTiles(RenderSystem &renderSystem, ResourceCache &resources, const Map &map,
                     const Culling::TileRange &range);
}
