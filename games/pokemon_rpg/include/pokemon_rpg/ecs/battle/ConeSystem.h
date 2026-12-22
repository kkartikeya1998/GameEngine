#pragma once
#include <vector>

#include "engine/math/Vec2.h"
#include "engine/physics/Shapes.h"

namespace engine { class Registry; }
namespace engine { class SpatialIndex; }

namespace pokemon_rpg
{
class INavigationQuery;
struct ConeComponent;
struct MoveHit;

// ---------------------------------------------------------------------------
// ConeSystem — the moves that come out of their user and stay with it (Flamethrower):
// runs down the windup of every action whose motion is a ConeState, then creates its
// ConeComponent; and runs every one of those until its duration is over, when the
// action is finished.
//
// Its user may walk meanwhile: the jet goes with it and turns to the aim. An aim nearer
// than the range is moved out to it when the jet starts, so its user doesn't walk past it.
// Every opposing combatant the jet touches (triangleOf) at its height is hit once,
// unless a wall, or a prop as high as the jet, is between its user and the target.
//
// When its user is hit, or no longer fights, the jet is over at once. Where one that
// had come out to its range is over, it leaves a ConeEndComponent entity.
// ---------------------------------------------------------------------------
namespace ConeSystem
{
    void update(engine::Registry &registry, const INavigationQuery &navigation, const engine::SpatialIndex &spatial,
                std::vector<MoveHit> &hits, float dt);

    // Ends every cone whose user blows no more, as update would: for after a
    // battle, when update doesn't run.
    void endAbandoned(engine::Registry &registry);

    // What it hits in at its age, with its tip at `tip`.
    engine::Shapes::Triangle triangleOf(engine::Vec2f tip, const ConeComponent &cone);
}

} // namespace pokemon_rpg
