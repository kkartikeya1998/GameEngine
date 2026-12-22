#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <variant>

#include "engine/assets/AssetHandle.h"
#include "engine/math/Vec2.h"
#include "pokemon_rpg/content/metadata/MoveMetadata.h"
#include "pokemon_rpg/ecs/battle/BurstComponent.h"
#include "pokemon_rpg/ecs/battle/ConeComponent.h"
#include "pokemon_rpg/ecs/battle/DashState.h"
#include "pokemon_rpg/ecs/battle/ProjectileComponent.h"
#include "pokemon_rpg/ecs/battle/WaveComponent.h"

namespace pokemon_rpg
{
/// @file
/// What an actor is doing (docs/11_actor_state, D90, D91). Changed only through
/// ActorAction (D92); MoveMotionSystem advances the motion inside a UsingMove,
/// BattleDirector runs a Hurt down.

/// The runtime data of a move's motion: one alternative per motion type
/// (MotionRegistry's C++ types, D52). A new motion adds its state here, and
/// every std::visit over it (ActorRules::locksOf, ActorAction::homeOf) fails to
/// compile until it handles it.
using MotionState = std::variant<DashState, WaveState, ProjectileState, BurstState, ConeState>;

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

/// Stopped by a hit for `left` seconds more (D101, D105): it can't walk,
/// jump or start a move; its z still falls. Then Ready. Meanwhile it moves by
/// `push` (world px/s, D240), away from who hit it: 0 and it stands.
struct Hurt
{
    float left = 0.f;
    engine::Vec2f push{0.f, 0.f};
};

using ActionState = std::variant<Ready, UsingMove, Hurt>;

/// Why a move ends before its motion does (ActorAction::interrupt, D103).
enum class InterruptReason : std::uint8_t
{
    BattleEnded, // its battle is over (BattleDirector::release, D104)
    Hit,         // a hit landed on it
};

/// An attack press refused for a moment (busy, on cooldown, in the air; D99):
/// the move in `slot`, aimed at `aim` (world px, the press's), tried again
/// each step while `left` (seconds) lasts. Kept by BattleDirector.
struct KeptAttack
{
    std::size_t slot = 0;
    engine::Vec2f aim{0.f, 0.f};
    float left = 0.f;
};

/// Comes with `creature` (D94) and is re-added by PlayerCarryOver (not
/// carried: the player arrives Ready, with nothing kept).
struct ActionComponent
{
    ActionState state;
    std::optional<KeptAttack> kept; // at most one; a newer press replaces it
};

} // namespace pokemon_rpg
