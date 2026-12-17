#pragma once

#include <string>
#include <variant>

#include "engine/assets/AssetHandle.h"
#include "pokemon_rpg/content/metadata/MoveMetadata.h"
#include "pokemon_rpg/ecs/battle/DashState.h"

namespace pokemon_rpg
{
/// @file
/// What an actor is doing (docs/actor_state, D90, D91). Changed only through
/// ActorAction (D92); MoveMotionSystem advances the motion inside a UsingMove.

/// The runtime data of a move's motion: one alternative per motion type
/// (MotionRegistry's C++ types, D52). A new motion adds its state here, and
/// every std::visit over it (ActorRules::locksOf, ActorAction::homeOf) fails to
/// compile until it handles it.
using MotionState = std::variant<DashState>;

/// Doing nothing in particular: free to start a move.
struct Ready
{
};

/// Using a move: which one, the clip played meanwhile and its motion's state.
struct UsingMove
{
    engine::AssetHandle<MoveMetadata> move;
    std::string clip = "walk"; // "attack" if the user's set has one
    MotionState motion;
};

using ActionState = std::variant<Ready, UsingMove>;

/// Comes with `creature` (D94) and is re-added by PlayerCarryOver (not
/// carried: the player arrives Ready).
struct ActionComponent
{
    ActionState state;
};

} // namespace pokemon_rpg
