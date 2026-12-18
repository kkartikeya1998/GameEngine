#pragma once
#include <vector>

#include "engine/ecs/EntityID.h"
#include "engine/math/AABB.h"
#include "engine/math/Vec2.h"

namespace engine { class Registry; struct CollisionComponent; struct PositionComponent; }

namespace pokemon_rpg
{
class INavigationQuery;
class SpatialIndex;
struct MoveHit;

// ---------------------------------------------------------------------------
// MoveMotionSystem — advances every move in motion (D52, docs/05_battle §8.5):
// the motion of each ActionComponent that is UsingMove (D91). Today that is
// the dash (DashState):
//   - Windup: for `windup` s MovementSystem moves the user; the origin follows
//     it and `dir` turns to the aim, which it faces. The rest of the step that ends it goes to Out.
//   - Out: moves `speed · dt` along `dir`, swept in sub-steps of at most half
//     the box's smallest side, so it can't pass through a thin collider. The
//     first opposing combatant it touches (earliest along the sweep, lower
//     id on a tie) stops it exactly at contact and appends one MoveHit. It
//     hits only a target whose span (CollisionQuery::spanOf at its
//     ElevationComponent's z) overlaps [z, z + reach] above the dasher's
//     feet (D85): one that jumped higher is missed. Its body blocks the dash like a
//     wall only where their spans overlap; else the dash goes on under it. A wall, the
//     map's edge or a solid non-combatant (INavigationQuery, the dasher's
//     volume at its z) stops it just before. At `maxDistance` it turns back. Either way: Back.
//   - Back: moves towards `origin` at `speed`, and at it the action is
//     finished (ActorAction::finish: Ready). The way back retraces a path
//     that was free; it isn't checked.
//   - An entity that is no longer a combatant (the battle ended) is snapped
//     to its origin and its action finished; one without a position too.
// Each move re-indexes the entity in `spatial` at its collider, so later
// queries in the step see where it is. Velocity is set along `dir` for
// facing only (DirectionSystem runs after) on entities moved by
// MovementSystem, and zeroed at the end. Adds and removes no component (it
// walks the actions with `each`). Pure: no events, no statics.
// ---------------------------------------------------------------------------
namespace MoveMotionSystem
{
    void update(engine::Registry &registry, const INavigationQuery &navigation, SpatialIndex &spatial,
                std::vector<MoveHit> &hits, float dt);

    // The middle of the entity's box, or its position without one.
    engine::Vec2f centreOf(const engine::CollisionComponent *collision, const engine::PositionComponent &pos);

    // The unit vector from `from` to `aim`, or `otherwise` if they are the same point.
    engine::Vec2f directionTo(engine::Vec2f from, engine::Vec2f aim, engine::Vec2f otherwise);

    // The fraction t in [0, 1] of `delta` at which box `a`, moved by
    // t · delta, first overlaps `b` (0 if it overlaps already), or a negative
    // value if it doesn't within delta. At t the boxes touch edge to edge.
    float sweepEntry(const engine::AABB &a, engine::Vec2f delta, const engine::AABB &b);
}

} // namespace pokemon_rpg
