#pragma once
#include <optional>
#include "engine/ecs/EntityID.h"
#include "engine/math/Vec2.h"
#include "pokemon_rpg/world/Traversal.h"

namespace engine { class Registry; }
namespace engine { struct CollisionComponent; }

namespace pokemon_rpg
{
class INavigationQuery;

// ---------------------------------------------------------------------------
// FreeSpot — where an entity whose box overlaps something can stand instead
// (docs/06_exp_evo, E09). MovementSystem refuses every step whose box overlaps a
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
    // most `maxDistance` px away on each axis; nullopt if there is none. `z` is
    // the entity's elevation: what is wholly below it isn't in its way.
    std::optional<engine::Vec2f> nearest(const INavigationQuery &navigation, const engine::CollisionComponent &collider,
                                 engine::Vec2f position, engine::EntityID self, Traversal traversal, float maxDistance,
                                 float z = 0.f);

    // Moves `entity` (PositionComponent) to nearest(...) of its collider,
    // with the tiles its locomotion profile may cross (LocomotionRules; on foot without a LocomotionComponent).
    // Returns whether it moved. Nothing without a position or a collider, or
    // when no free position is near enough.
    bool settle(engine::Registry &registry, engine::EntityID entity, const INavigationQuery &navigation, float maxDistance);
}

} // namespace pokemon_rpg
