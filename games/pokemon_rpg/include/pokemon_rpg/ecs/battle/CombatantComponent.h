#pragma once
#include <array>
#include <cstdint>

#include "pokemon_rpg/content/metadata/MoveMetadata.h"

namespace pokemon_rpg
{
// Which side of a battle a combatant fights on.
enum class BattleSide : std::uint8_t
{
    Player,
    Opponent,
};

// An entity fighting in the running battle (one still in reserve has a
// ReserveComponent instead). Runtime only: BattleDirector adds it when the
// entity joins and removes it when it leaves, so systems ask has<> to change
// behaviour (CreatureAISystem skips combatants). `cooldowns` are the seconds
// before the move in each slot can be used again (D174), counted down by the director. What it wants to do is
// its ActorIntentComponent's `attack` (docs/11_actor_state, D95).
struct CombatantComponent
{
    BattleSide side = BattleSide::Player;
    std::array<float, kMaxMoves> cooldowns{};
};

} // namespace pokemon_rpg
