#pragma once
#include "engine/ecs/EntityID.h"

namespace engine { class Registry; }

namespace pokemon_rpg
{

// ---------------------------------------------------------------------------
// HealthService — the only code that changes HealthComponent after it is
// created (D66). Spawn ("creature", "health") and PlayerCarryOver create it, and
// PartyService replaces it with the rest of the Pokemon when another leads;
// battle damage, the loss restore, item heals and level-ups go through here.
//
// Every method does nothing (and returns 0) for an entity without a
// HealthComponent. Amounts below 0 count as 0. HP stays within 0..max.
//
// Owned by GameSession, before the services that hold it. Registry is the
// session's World's, declared before this service, so it outlives it.
// ---------------------------------------------------------------------------
class HealthService
{
public:
    explicit HealthService(engine::Registry &registry) : registry_(registry) {}

    // Lowers HP by `amount`, not below 0. Returns the HP lost.
    int damage(engine::EntityID entity, int amount);

    // Raises HP by `amount`, not above max. Returns the HP restored.
    int heal(engine::EntityID entity, int amount);

    // Sets HP to max.
    void restore(engine::EntityID entity);

    // Sets max HP (at least 1) and keeps the damage taken: current HP moves by
    // as much as max did, clamped to 0..max. A creature with HP left keeps at
    // least 1, and one with none stays at 0.
    void setMax(engine::EntityID entity, int max);

private:
    engine::Registry &registry_;
};

} // namespace pokemon_rpg
