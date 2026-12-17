#pragma once
#include <string>
#include "engine/math/Rect.h"
#include "engine/math/Vec2.h"

namespace engine
{
// The part of a sprite's presentation that changes over time. Written
// every frame by AnimationSystem for animated entities; written once
// at creation for static entities. Creators always set sourceTileSize
// (from the sheet or the animation clip); 0 means "not set".
struct SpriteFrameComponent {
    std::string name;         // current runtime frame name (debug/lookup)
    std::string texturePath;
    IntRect textureRect;
    int sourceTileSize = 0;
    // Image px from the position to where the frame's bottom centre is drawn
    // (+y down): the clip's offset plus the frame's (AnimationSet::Clip::
    // offsetOf). 0 for frames of a sheet. The renderer scales it like the frame.
    Vec2f offset{};

    SpriteFrameComponent() = default;
    SpriteFrameComponent(std::string name, std::string texturePath, IntRect textureRect, int sourceTileSize)
        : name(std::move(name)), texturePath(std::move(texturePath)), textureRect(textureRect), sourceTileSize(sourceTileSize) {}
};

} // namespace engine
