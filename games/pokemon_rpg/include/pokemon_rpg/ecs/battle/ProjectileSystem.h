#pragma once
#include <vector>

#include "engine/math/AABB.h"
#include "engine/math/Rect.h"
#include "engine/math/Vec2.h"

namespace engine { class Registry; }
namespace engine { class SpatialIndex; }

namespace pokemon_rpg
{
class INavigationQuery;
struct MoveHit;
struct ProjectileShape;

// ---------------------------------------------------------------------------
// ProjectileSystem — the moves that shoot (Ember): runs down the windup of every
// action whose motion is a ProjectileState, then finishes the action and creates
// the projectile in the middle of its user; and moves every ProjectileComponent.
//
// It flies straight and is over at the first of these. Whichever it was, it leaves a
// ProjectileEndComponent entity: on the middle of the combatant it hit, at its own
// height kept within the body (D189), or else where it stopped.
//   - an opposing combatant its cube touches (the earliest on the way, the lower
//     id on a tie): one MoveHit. One whose span the cube's misses (it jumped over
//     it) doesn't stop it. Nor do its own side, reserves and other Pokemon.
//   - a wall, the map's edge or a solid thing that isn't a mover (a prop), at the
//     cube's height. These stop its middle, not its cube, so its user can shoot
//     along a wall it stands at. Water doesn't stop it.
//   - the edge of `limits` (a battle's field, or the map), also by its middle.
//   - its range, or its attacker no longer fighting.
// The way is swept, so it passes through nothing however fast it is.
// ---------------------------------------------------------------------------
namespace ProjectileSystem
{
    void update(engine::Registry &registry, const INavigationQuery &navigation, const engine::SpatialIndex &spatial,
                const engine::FloatRect &limits, std::vector<MoveHit> &hits, float dt);

    // Ends every projectile whose attacker no longer fights, as update would, and
    // moves none: for after a battle, when update doesn't run.
    void endAbandoned(engine::Registry &registry);

    // The footprint of the cube of a projectile whose middle is above `centre`.
    engine::AABB footprintOf(engine::Vec2f centre, const ProjectileShape &shape);
}

} // namespace pokemon_rpg
