#pragma once

// The battle AI of a non-player combatant (BattleAISystem, B11): seconds until
// it next decides, and the distance (world px) it tries to keep. Added to the
// opponent by BattleDirector at start, removed when the battle ends.
struct BattleAIComponent
{
    float thinkTimer = 0.f;
    float preferredRange = 0.f;
};
