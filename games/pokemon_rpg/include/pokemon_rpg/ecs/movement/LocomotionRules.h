#pragma once

#include <cstdint>

#include "engine/ecs/EntityID.h"
#include "pokemon_rpg/ecs/movement/LocomotionComponent.h"
#include "pokemon_rpg/world/Traversal.h"

namespace engine { class Registry; }

namespace pokemon_rpg
{
// How a mode's z moves (MovementSystem picks the VerticalMotion call by it).
enum class VerticalModel : std::uint8_t
{
    Ballistic, // on its floor, or in a jump's or a fall's arc (VerticalMotion::step)
    Hover,     // held at a height above its floor (VerticalMotion::hover, D111)
};

// The clips a mode's gait plays (MovementAnimationSystem): standing, walking, sprinting.
struct LocomotionClips
{
    const char *idle = "idle";
    const char *walk = "walk";
    const char *run = "run";
};

// What a locomotion mode gives its actor (D109). No speed scale: no mode
// differs in speed yet.
struct LocomotionProfile
{
    Traversal passable = Traversal::Walking; // the tiles it may cross (INavigationQuery::isPassable)
    bool jumpAllowed = true;
    VerticalModel vertical = VerticalModel::Ballistic;
    LocomotionClips clips;
};

// ---------------------------------------------------------------------------
// LocomotionRules — the profile of each locomotion mode. Pure; read by
// MovementSystem, the dash (MoveMotionSystem), FreeSpot and
// MovementAnimationSystem, and by ActorRules (jumpAllowed). No function
// changes a mode yet.
// ---------------------------------------------------------------------------
namespace LocomotionRules
{
    // On foot: walking tiles, may jump, ballistic, idle / walk / run.
    LocomotionProfile profileOf(const OnFoot &);

    // Flying: walking and flying tiles (ground and water, never walls; D112),
    // no jump (D113), hover, "hover" standing and moving (D115; a set
    // without one plays its on-foot clips, MovementAnimationSystem).
    LocomotionProfile profileOf(const Flying &);

    // The profile of whichever mode it is (a mode without a profileOf overload doesn't compile).
    LocomotionProfile profileOf(const LocomotionMode &mode);

    // The profile of the entity's LocomotionComponent, or on foot without one.
    LocomotionProfile profileOf(const engine::Registry &registry, engine::EntityID id);
}

} // namespace pokemon_rpg
