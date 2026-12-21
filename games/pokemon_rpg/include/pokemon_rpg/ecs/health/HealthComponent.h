#pragma once

namespace pokemon_rpg
{
// Authoritative HP for any entity that can take damage or be healed.
// currentHP is the single source of truth — presentation (health bar fill,
// drain animation) reads from this but never writes it. Only HealthService
// changes it after spawn (D66); PartyService replaces it with the rest of the
// Pokemon when another leads.
struct HealthComponent {
    int currentHP = 0;
    int maxHP = 0;

    HealthComponent() = default;
    HealthComponent(int currentHP, int maxHP) : currentHP(currentHP), maxHP(maxHP) {}
};

} // namespace pokemon_rpg
