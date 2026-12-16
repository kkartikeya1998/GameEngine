#pragma once
#include <cstddef>
#include <cstdint>

#include "engine/math/Vec2.h"

namespace pokemon_rpg
{
// Which side of a battle a combatant fights on.
enum class BattleSide : std::uint8_t
{
    Player,
    Opponent,
};

// What a combatant wants to do this fixed step: use the move in `slot`, aimed
// at `aim` (world px). Set from the player's press by BattleCommands (B10,
// D59) or by the AI (B11); used once and cleared by BattleDirector::update.
struct CombatIntent
{
    bool attack = false;
    std::size_t slot = 0;
    engine::Vec2f aim{0.f, 0.f};
};

// An entity in the running battle. Runtime only: BattleDirector adds it at
// start and removes it when the battle ends, so systems ask has<> to change
// behaviour (CreatureAISystem skips combatants). `cooldown` is the seconds
// before the next move, counted down by the director.
struct CombatantComponent
{
    BattleSide side = BattleSide::Player;
    float cooldown = 0.f;
    CombatIntent intent;
};

} // namespace pokemon_rpg
