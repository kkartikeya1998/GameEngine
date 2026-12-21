#pragma once
#include "engine/ecs/EntityID.h"
#include "engine/math/AABB.h"

namespace engine { class Registry; }

namespace pokemon_rpg
{
// What is still seen of somebody who leaves the world (FaintEffect, CatchEffect).
namespace Picture
{
    // A new entity with the look, position, facing and elevation of `entity`, in the frame
    // it shows now, and nothing else: no collider, no brain, no life of its own. NullEntity,
    // and nothing is made, for one that isn't drawn. Call it before `entity` is gone.
    engine::EntityID of(engine::Registry &registry, engine::EntityID entity);

    // Where `entity` stands: its collider's box, or the point it is at. For the shadow
    // of a picture, which has no collider.
    engine::AABB footprintOf(const engine::Registry &registry, engine::EntityID entity);
}

} // namespace pokemon_rpg
