#pragma once
#include <string>
#include "engine/ecs/ComponentRegistry.h"
#include "engine/math/Vec2.h"
#include "engine/render/RenderLayer.h"

// "sprite": one frame of a Sheet. Lengths are in pixels of the sheet's image.
// Adds SpriteAssetComponent and SpriteFrameComponent.
struct SpriteDef
{
    std::string sheet;
    std::string frame;
    float scale = 1.f; // multiplies the sheet's scale
    RenderLayer layer = RenderLayer::Characters;
    float sortOffset = 0.f; // moves the depth line from the entity's position, down if positive
};

// "collider": a box whose bottom centre is the entity's position plus offset.
// Adds CollisionComponent.
struct ColliderDef
{
    enum class Unit
    {
        Pixels, // of the sprite's image, scaled like the sprite
        Tiles
    };

    Vec2f offset;
    Vec2f size;
    bool solid = true;
    Unit unit = Unit::Pixels;
};

// Registers the components above (docs/assets/FORMAT.md §7).
void registerEngineComponents(ComponentRegistry &components);
