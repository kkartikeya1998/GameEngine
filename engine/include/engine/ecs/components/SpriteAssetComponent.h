#pragma once
#include <optional>
#include <string>
#include "engine/render/RenderLayer.h"

// Identity + placement metadata for a renderable entity. Set once at
// spawn time; AnimationSystem never touches this.
struct SpriteAssetComponent {
    std::string assetId;          // permanent metadata lookup id
    float renderScale = 1.f;
    RenderLayer layer = RenderLayer::Terrain;
    float z = 0.f;                // static z — used as-is by tiles; entities override at submit time with position-derived depth
    // Set for entities made from a prefab: world pixels added to the entity's
    // y to get its draw depth. Unset: the depth comes from the collider.
    std::optional<float> sortOffset;

    SpriteAssetComponent() = default;
    SpriteAssetComponent(std::string assetId, RenderLayer layer, float renderScale = 1.f, float z = 0.f)
        : assetId(std::move(assetId)), renderScale(renderScale), layer(layer), z(z) {}
};