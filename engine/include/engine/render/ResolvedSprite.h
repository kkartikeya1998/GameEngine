#pragma once
#include <string>
#include "engine/render/Color.h"
#include "engine/math/Rect.h"
#include "engine/math/Vec2.h"
#include "engine/resources/ResourceHandles.h"

namespace engine
{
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
    // How far the sprite is drawn in flashColor: 0 its own colours, 1 a silhouette in
    // that colour, white by default (alpha kept). RenderSystem::submit clamps it to 0..1.
    float flash = 0.f;
    // Stretched to `stretchX` times its width, turned by `rotation` degrees
    // (clockwise on the screen), then mirrored left to right, each around `pivot`,
    // a world point. The depth stays the caller's.
    float rotation = 0.f;
    bool mirrored = false;
    Vec2f pivot{};
    float stretchX = 1.f;
    Color flashColor = Color::White;
};

} // namespace engine
