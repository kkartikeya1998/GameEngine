#pragma once

#include <cstdint>

#include "engine/ecs/EntityID.h"
#include "pokemon_rpg/ecs/movement/LocomotionComponent.h"
#include "pokemon_rpg/ecs/movement/VerticalMotion.h"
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
// MovementAnimationSystem, and by ActorRules (jumpAllowed). request and
// touchDown are the only writers of a mode (D92, D110).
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

    // A request to become `kind` (D110). Refused (false) for a kind not in
    // `modes`. On foot -> Flying only when `grounded` (not mid-jump): it takes
    // off. Flying -> on foot: it lands (Flying{landing}), and is on foot at
    // touchDown. Flying while landing: the landing is called off. Asking for
    // the kind it is already in is taken and changes nothing. Whether a
    // landing spot is fit to stand on is the caller's (MovementSystem).
    bool request(LocomotionComponent &locomotion, LocomotionKind kind, bool grounded);

    // A landing flyer touched its floor: on foot. Nothing otherwise.
    void touchDown(LocomotionComponent &locomotion);

    // Whether it is on its wings, also while it lands: until touchDown.
    bool isFlying(const LocomotionComponent *locomotion);

    // Whether it is coming down to land.
    bool isLanding(const LocomotionComponent *locomotion);

    // The kind it is or, while landing, is about to be (on foot).
    LocomotionKind goalOf(const LocomotionComponent &locomotion);

    // How far above its floor a hovering entity holds (world px): 0 while
    // landing; in a battle (a CombatantComponent) hover.battleHeight, within a
    // dash's reach (D114); else hover.height.
    float hoverHeightOf(const engine::Registry &registry, engine::EntityID id, const VerticalMotion::Hover &hover);
}

} // namespace pokemon_rpg
