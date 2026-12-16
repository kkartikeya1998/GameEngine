#pragma once
#include <optional>
#include "engine/ecs/EntityID.h"
#include "engine/math/Vec2.h"
#include "pokemon_rpg/world/Traversal.h"

class INavigationQuery;
class Registry;
struct CollisionComponent;

// ---------------------------------------------------------------------------
// FreeSpot — where an entity whose box overlaps something can stand instead
// (docs/exp_evo, E09). MovementSystem refuses every step whose box overlaps a
// solid entity or crosses a tile the entity can't, so an entity whose box
// already does (an evolution that grew or moved its collider) could never move
// again. Free means: in bounds, passable for `traversal`, blocked by no solid
// entity other than `self`.
// ---------------------------------------------------------------------------
namespace FreeSpot
{
    // `position` if the collider is free there, else the free position
    // nearest to it (whole pixels, square rings outwards, the nearest of a
    // ring by distance; ties go to the first found: up, then clockwise) at
    // most `maxDistance` px away on each axis; nullopt if there is none.
    std::optional<Vec2f> nearest(const INavigationQuery &navigation, const CollisionComponent &collider,
                                 Vec2f position, EntityID self, Traversal traversal, float maxDistance);

    // Moves `entity` (PositionComponent) to nearest(...) of its collider,
    // with its MovementCapabilityComponent's traversal (walking without one).
    // Returns whether it moved. Nothing without a position or a collider, or
    // when no free position is near enough.
    bool settle(Registry &registry, EntityID entity, const INavigationQuery &navigation, float maxDistance);
}
