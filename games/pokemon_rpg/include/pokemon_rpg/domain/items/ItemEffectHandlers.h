#pragma once

#include <concepts>
#include <functional>
#include <string>
#include <typeindex>
#include <typeinfo>
#include <unordered_map>
#include <utility>

#include "engine/ecs/EntityID.h"
#include "pokemon_rpg/content/metadata/ItemEffects.h"

namespace engine { class EventBus; }
namespace engine { class Registry; }

namespace pokemon_rpg
{
class HealthService;

// What an item effect handler may use while one item is applied. Built by
// InventoryService::use for one call; the references are its own.
struct ItemUseContext
{
    engine::EntityID user;             // who used the item (the inventory's owner)
    const std::string &itemId;
    engine::Registry &registry;
    HealthService &health;     // a heal goes through it (D66)
    engine::EventBus &events;
    float tileSize;            // GameConfig::tileSize, to place popups above the user
    int healed = 0;            // HP restored so far; becomes UseOutcome::healed
};

// ---------------------------------------------------------------------------
// ItemEffectHandlers — how each item effect type is applied, keyed by its C++
// type (the data comes from ItemEffectRegistry, D32). InventoryService::use
// applies an item's effects in order through these; an effect type without a
// handler is skipped with a warning.
// ---------------------------------------------------------------------------
class ItemEffectHandlers
{
public:
    template <typename TEffect>
    using Handler = std::function<void(const TEffect &effect, ItemUseContext &ctx)>;
    using AnyHandler = std::function<void(const ItemEffect &effect, ItemUseContext &ctx)>;

    // Sets the handler of TEffect, replacing any earlier one.
    template <typename TEffect>
        requires std::derived_from<TEffect, ItemEffect>
    void add(Handler<TEffect> handler)
    {
        handlers_[std::type_index(typeid(TEffect))] =
            [handler = std::move(handler)](const ItemEffect &effect, ItemUseContext &ctx)
        { handler(static_cast<const TEffect &>(effect), ctx); }; // looked up by typeid(effect)
    }

    // The handler for effect's dynamic type, or nullptr.
    const AnyHandler *find(const ItemEffect &effect) const
    {
        const auto it = handlers_.find(std::type_index(typeid(effect)));
        return it == handlers_.end() ? nullptr : &it->second;
    }

    // heal: restores HP to the user's HealthComponent and shows a "+N HP"
    // popup (a user without one: WARN, nothing healed). interaction:
    // publishes InteractionRequested with one candidate (target: the user, no
    // target key), so the script runs on every use (D32).
    static ItemEffectHandlers withBuiltinEffects();

private:
    std::unordered_map<std::type_index, AnyHandler> handlers_;
};

} // namespace pokemon_rpg
