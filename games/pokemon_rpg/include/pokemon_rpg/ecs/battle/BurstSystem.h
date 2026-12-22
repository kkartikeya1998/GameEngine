#pragma once
#include <vector>

#include "engine/math/Rect.h"
#include "engine/math/Vec2.h"

namespace engine { class Registry; }
namespace engine { class SpatialIndex; }

namespace pokemon_rpg
{
class INavigationQuery;
struct BurstComponent;
struct MoveHit;

// ---------------------------------------------------------------------------
// BurstSystem — the moves that go off in a place (Lava Plume, Whirlpool): runs down
// the windup of every action whose motion is a BurstState, then finishes the action
// and creates the burst, and a BurstStartComponent entity for its art; and runs every
// BurstComponent.
//
// One without a range is in the middle of its user's footprint; one with a range at the
// aim, as near to it as the range, `limits` (a battle's field, or the map) and the walls
// and props on the way let it.
//
// Every opposing combatant in its reach (reachOf) and at its height is hit once, unless
// a wall, or a prop as high as the burst, is between the burst's middle and the
// target's. One that is groundOnly (Whirlpool, D178) lies on the map's ground, z 0, also
// when it is thrown off a rock, and hits only who has their feet there. It has no effect on
// who flies, at any height and until touchdown: a MoveHit that says so, once (D193). A
// jumper or somebody on a prop dodged it: nothing. It is over when it has grown, or when its attacker no longer fights; a hit
// on the attacker doesn't end it.
// ---------------------------------------------------------------------------
namespace BurstSystem
{
    // How far above the map's ground feet may be for a groundOnly burst (world px).
    inline constexpr float kGroundTolerance = 1.f;

    void update(engine::Registry &registry, const INavigationQuery &navigation, const engine::SpatialIndex &spatial,
                const engine::FloatRect &limits, std::vector<MoveHit> &hits, float dt);

    // Ends every burst whose attacker no longer fights, for after a battle,
    // when update doesn't run.
    void endAbandoned(engine::Registry &registry);

    // The radii of the ellipse it hits in at its age; {0, 0} in its delay.
    engine::Vec2f reachOf(const BurstComponent &burst);
}

} // namespace pokemon_rpg
