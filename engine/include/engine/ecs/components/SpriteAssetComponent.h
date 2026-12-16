#pragma once
#include <string>
#include "engine/render/RenderLayer.h"

namespace engine
{
// Identity + placement metadata for a renderable entity. Set once at
// spawn time; AnimationSystem never touches this.
struct SpriteAssetComponent {
    std::string assetId;          // permanent metadata lookup id
    float renderScale = 1.f;
    RenderLayer layer = RenderLayer::Terrain;
    float z = 0.f;                // static z — used as-is by tiles; entities override at submit time with position-derived depth
    float sortOffset = 0.f;       // world pixels added to the entity's y to get its draw depth

    SpriteAssetComponent() = default;
    SpriteAssetComponent(std::string assetId, RenderLayer layer, float renderScale = 1.f, float z = 0.f)
        : assetId(std::move(assetId)), renderScale(renderScale), layer(layer), z(z) {}
};

} // namespace engine
