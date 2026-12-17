#pragma once
#include <limits>
#include <string>
#include "engine/ecs/ComponentRegistry.h"
#include "engine/math/Vec2.h"
#include "engine/render/RenderLayer.h"

namespace engine
{
// "sprite": one frame of a Sheet, or whatever the entity's "animation" plays.
// With an animation, the image and its scale are the animation set's, and a
// sheet (e.g. one inherited from a prop) isn't used. Lengths are in pixels of
// the image. Adds SpriteAssetComponent and SpriteFrameComponent.
struct SpriteDef
{
    std::string sheet; // empty, like frame, when only an animation supplies the image
    std::string frame;
    float scale = 1.f; // multiplies the sheet's or animation set's scale
    RenderLayer layer = RenderLayer::Characters;
    float sortOffset = 0.f; // moves the depth line from the entity's position, down if positive
};

// "animation": plays the clips of an AnimationSet on the entity's sprite.
// Adds AnimationComponent.
struct AnimationDef
{
    std::string set;
    std::string initial; // the first clip
};

// "collider": a box whose bottom centre is the entity's position plus offset.
// `offset` is [x, y] or [x, y, z] and `size` [width, depth] or [width, depth,
// height]: without a height the box is unbounded upwards. Adds CollisionComponent.
struct ColliderDef
{
    enum class Unit
    {
        Pixels, // of the sprite's image, scaled like the sprite
        Tiles
    };

    Vec2f offset;
    Vec2f size;
    float offsetZ = 0.f;
    float sizeZ = std::numeric_limits<float>::infinity(); // the height
    bool solid = true;
    Unit unit = Unit::Pixels;
};

// Registers the components above (docs/04_assets/FORMAT.md §7).
void registerEngineComponents(ComponentRegistry &components);

} // namespace engine
