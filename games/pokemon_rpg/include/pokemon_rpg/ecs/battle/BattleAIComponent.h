#pragma once

#include <cstdint>

namespace pokemon_rpg
{
// An opponent's part in the turns (D129).
enum class BattleTurn : std::uint8_t
{
    Waiting,   // circles the player until its turn comes
    Attacking, // has the turn: flies in and attacks, as a single opponent does
    Lingering, // stands where its attack ended, so it can be answered
};

// The battle AI of an opponent (BattleAISystem, B11). Runtime only: added to
// every opponent by BattleDirector at the battle's start, a reserve too (it
// circles), and removed when the opponent leaves. The director fills `order` and
// `preferredRange` and starts the rest afresh when a reserve joins; from then on
// only BattleAISystem writes it. It walks at its FreeMovementComponent's speed (D97).
struct BattleAIComponent
{
    // Its place in the roster: of two that waited equally long the lower goes first.
    int order = 0;
    // Seconds of jitter (0–0.5 s, D54) still to wait before the next attack.
    // Drawn when the AI attacks; counts down only once the combatant's
    // cooldown is over, so the wait between attacks is cooldown + jitter.
    float thinkTimer = 0.f;
    // The reach of the move in slot 0 (world px; a dash's range): the AI
    // closes until a dash this long would touch the player. 0 (no dash move):
    // it neither approaches nor attacks (D61), nor takes a turn.
    float preferredRange = 0.f;

    BattleTurn turn = BattleTurn::Waiting;
    float turnTime = 0.f; // seconds in `turn` so far
    bool struck = false;  // Attacking: its move has begun

    float side = 1.f;        // which way round it circles: 1 clockwise on the screen, -1 the other way
    float sideRest = 0.f;    // seconds before it may turn round again
    bool circling = false;   // whether it circled in the last step, so a standstill means something is in its way
};

} // namespace pokemon_rpg
