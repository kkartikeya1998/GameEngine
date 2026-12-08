#pragma once
#include <string>
#include <SFML/Graphics/Rect.hpp>
#include "engine/resources/ResourceHandles.h"

// What RenderSystem needs to actually draw one sprite, after resolving
// SpriteAssetComponent + SpriteFrameComponent + world position at
// submit() time. Proposed replacement for IRenderer::drawEntity's
// RenderComponent parameter — needs IRenderer.h/SFMLRenderer.cpp review.
struct ResolvedSprite {
    std::string texturePath;
    sf::IntRect textureRect;
    int sourceTileSize;
    float renderScale;
    float x;
    float y;
    // Set when the caller already holds a handle (tiles, via the atlas); the
    // renderer then skips the path lookup. Otherwise texturePath is used.
    TextureHandle texture{};
};