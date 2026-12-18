#pragma once

namespace pokemon_rpg
{
// The battle AI of a non-player combatant (BattleAISystem, B11). Runtime
// only: added to an opponent by BattleDirector when it joins, which fills
// `preferredRange`, and removed when it leaves the battle. It walks at its
// FreeMovementComponent's speed (D97).
struct BattleAIComponent
{
    // Seconds of jitter (0–0.5 s, D54) still to wait before the next attack.
    // Drawn when the AI attacks; counts down only once the combatant's
    // cooldown is over, so the wait between attacks is cooldown + jitter.
    float thinkTimer = 0.f;
    // The reach of the move in slot 0 (world px; a dash's range): the AI
    // closes until a dash this long would touch the player. 0 (no dash move):
    // it neither approaches nor attacks (D61).
    float preferredRange = 0.f;
};

} // namespace pokemon_rpg
