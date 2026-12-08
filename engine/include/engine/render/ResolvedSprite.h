#pragma once
#include <string>
#include "engine/math/Rect.h"
#include "engine/resources/ResourceHandles.h"

// What the renderer needs to draw one sprite: built by the caller from
// SpriteAssetComponent + SpriteFrameComponent + world position.
struct ResolvedSprite {
    std::string texturePath;
    IntRect textureRect;
    int sourceTileSize;
    float renderScale;
    float x;
    float y;
    // Callers may leave it unset and give texturePath instead: RenderSystem::
    // submit looks the path up in the ResourceCache, so the renderer always
    // gets a valid handle (tiles already carry the atlas's).
    TextureHandle texture{};
};