#pragma once

#include "engine/render/Color.h"
#include "engine/render/RenderLayer.h"

namespace flappy
{
// Flappy's own components. Plain structs (ComponentPool rejects polymorphic
// types). Entities also use the engine's PositionComponent (centre-bottom
// anchor, like CollisionComponent::resolve), VelocityComponent and
// CollisionComponent.

// The player's bird. alive turns false once, when it crashes.
struct BirdComponent
{
    bool alive = true;
};

// One pipe of a pair. The bottom pipe carries the pair's score flag, so a
// pair scores once.
struct PipeComponent
{
    bool top = false;
    bool scored = false;
};

// Counts scrolled distance; a new pipe pair spawns every pipeSpacing pixels.
struct SpawnerComponent
{
    float distance = 0.f;
};

// A flat-coloured block, drawn centre-bottom at the entity's position.
struct ShapeComponent
{
    float width = 0.f;
    float height = 0.f;
    engine::Color color;
    engine::RenderLayer layer = engine::RenderLayer::Characters;
    float z = 0.f;
};

} // namespace flappy
