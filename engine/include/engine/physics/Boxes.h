#pragma once
#include <optional>

#include "engine/ecs/EntityID.h"
#include "engine/math/AABB.h"
#include "engine/physics/Volume.h"

namespace engine
{
class Registry;
struct CollisionComponent;

// ---------------------------------------------------------------------------
// Boxes — an entity's collider as a box in the world. The only place a collider
// becomes a Volume. z, how high the entity's feet are in world px above the
// ground, is always handed in: the engine reads no height from a component
// (D235), and a game without heights leaves it out.
// ---------------------------------------------------------------------------
namespace Boxes
{
    // The entity's collider where it is now, on the ground plane. None without a
    // position or a collider.
    std::optional<AABB> boxOf(const Registry &registry, EntityID id);

    // The vertical span of `collider` at z: from z + offsetZ up by sizeZ
    // (unbounded without a height). From z up, unbounded, without a collider.
    ZSpan spanOf(const CollisionComponent *collider, float z = 0.f);

    // The volume of `collider` for an entity at (x, y, z): the footprint
    // CollisionComponent::resolve gives, and spanOf.
    Volume volumeOf(const CollisionComponent &collider, float x, float y, float z = 0.f);

    // The same, or a point footprint of unbounded height without a collider.
    Volume volumeOf(const CollisionComponent *collider, float x, float y, float z = 0.f);
}

} // namespace engine
