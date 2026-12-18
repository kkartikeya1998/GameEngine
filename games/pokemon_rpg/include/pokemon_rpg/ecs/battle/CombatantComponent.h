#pragma once
#include <cstdint>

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
// behaviour (CreatureAISystem skips combatants). `cooldown` is the seconds
// before the next move, counted down by the director. What it wants to do is
// its ActorIntentComponent's `attack` (docs/11_actor_state, D95).
struct CombatantComponent
{
    BattleSide side = BattleSide::Player;
    float cooldown = 0.f;
};

} // namespace pokemon_rpg
