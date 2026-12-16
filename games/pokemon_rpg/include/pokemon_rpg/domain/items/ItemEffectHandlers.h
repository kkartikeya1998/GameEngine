#pragma once

#include <string>

#include "engine/ecs/EntityID.h"
#include "engine/utility/TypeDispatcher.h"
#include "pokemon_rpg/content/metadata/ItemEffects.h"

namespace engine { class EventBus; }
namespace engine { class Registry; }

namespace pokemon_rpg
{
class HealthService;

/// @file
/// How item effects are applied: the handler of each effect type
/// (ItemEffectHandlers) and what a handler may use (ItemUseContext).

/// What an item effect handler may use while one item is applied. Built by
/// InventoryService::use for one call; the references are its own.
struct ItemUseContext
{
    engine::EntityID user;             ///< who used the item (the inventory's owner)
    const std::string &itemId;
    engine::Registry &registry;
    HealthService &health;     ///< a heal goes through it (D66)
    engine::EventBus &events;
    float tileSize;            ///< GameConfig::tileSize, to place popups above the user
    int healed = 0;            ///< HP restored so far; becomes UseOutcome::healed
};

/// How each item effect type is applied, keyed by its C++ type (the data
/// comes from ItemEffectRegistry, D32): `add<TEffect>(handler)`,
/// `find(effect)`, `missing(ItemEffectRegistry::types())`
/// (engine::TypeDispatcher). InventoryService::use applies an item's effects
/// in order through these; an effect type without a handler is skipped with a
/// warning.
class ItemEffectHandlers : public engine::TypeDispatcher<ItemEffect, void, ItemUseContext &>
{
public:
    /// heal: restores HP to the user's HealthComponent and shows a "+N HP"
    /// popup (a user without one: WARN, nothing healed). interaction:
    /// publishes InteractionRequested with one candidate (target: the user, no
    /// target key), so the script runs on every use (D32).
    static ItemEffectHandlers withBuiltinEffects();
};

} // namespace pokemon_rpg
