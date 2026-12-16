#pragma once
#include "engine/math/Rect.h"
#include "engine/render/RenderLayer.h"
#include "engine/resources/ResourceHandles.h"

namespace engine
{
// What to draw in one grid cell: a rectangle of a texture. The game decides
// which tile that is; the engine has no notion of a tileset.
struct TileDrawInfo {
    TextureHandle texture; // must be valid
    IntRect textureRect;
    float renderScale = 1.f;
    RenderLayer layer = RenderLayer::Terrain;
    float z = 0.f;
};

} // namespace engine
