#pragma once

#include <cstddef>
#include <optional>
#include "engine/ecs/EntityID.h"
#include "pokemon_rpg/ecs/battle/CreatureComponent.h"
#include "pokemon_rpg/ecs/battle/ExperienceComponent.h"
#include "pokemon_rpg/ecs/battle/StatsComponent.h"
#include "pokemon_rpg/ecs/health/HealthComponent.h"
#include "pokemon_rpg/ecs/inventory/InventoryComponent.h"

namespace engine { class Registry; }

namespace pokemon_rpg
{

// The player state that survives a map change (D23): taken from the old
// player before the registry is cleared, given to the new one once it spawned.
// The creature, its exp and its stats come along (E05): the new player is
// spawned from the prefab at its starting level.
struct PlayerCarryOver
{
    InventoryComponent inventory;
    HealthComponent health;
    std::optional<CreatureComponent> creature;     // none if the old player had none
    std::optional<ExperienceComponent> experience;
    std::optional<StatsComponent> stats;
    std::size_t lastUsedMove = 0; // MovesetComponent::lastUsed
};

// Copies the carried state of `player`. Components it lacks stay default (or empty).
PlayerCarryOver takePlayerCarryOver(engine::Registry &registry, engine::EntityID player);

// Replaces the inventory and health of `player` with the carried ones, and its
// creature, exp and stats with those carried; its moveset, if it has one, keeps
// the last used slot. A player given a creature gets an
// ElevationComponent and an ActionComponent too if it lacks them: grounded and
// Ready, as neither is carried.
void applyPlayerCarryOver(engine::Registry &registry, engine::EntityID player, const PlayerCarryOver &carried);

} // namespace pokemon_rpg
