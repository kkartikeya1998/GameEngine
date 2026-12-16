#pragma once

namespace pokemon_rpg
{
// The health bar of a combatant (B07 draws it). `shown` is the fill, 0..1,
// eased towards currentHP / maxHP; it starts full. Added and removed with
// CombatantComponent by BattleDirector.
struct HealthBarComponent
{
    float shown = 1.f;
    float hideTimer = 0.f;
};

} // namespace pokemon_rpg
