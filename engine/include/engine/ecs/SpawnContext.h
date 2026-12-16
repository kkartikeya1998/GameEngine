#pragma once
#include <any>
#include <cstddef>
#include <utility>
#include <vector>
#include "engine/ecs/Registry.h"

namespace engine
{
class AssetDatabase;

// ---------------------------------------------------------------------------
// ComponentDefs — the parsed, checked component definitions of one entity
// kind: at most one per definition type. Made by ComponentRegistry::parse and
// only meaningful for that registry. Immutable; spawn from it as often as needed.
// ---------------------------------------------------------------------------
class ComponentDefs
{
public:
    // Null when the entity has no component with this definition.
    template <typename TDef>
    const TDef *find() const
    {
        for (const Slot &slot : slots_)
            if (const TDef *def = std::any_cast<TDef>(&slot.def))
                return def;
        return nullptr;
    }

    std::size_t size() const { return slots_.size(); }

private:
    friend class ComponentRegistry;

    struct Slot
    {
        std::size_t entry; // index into the registry's entries
        std::any def;
    };

    std::vector<Slot> slots_; // in registration order
};

// ---------------------------------------------------------------------------
// SpawnContext — what a component's spawn function works with: the new entity
// and the definitions of all its components.
// ---------------------------------------------------------------------------
class SpawnContext
{
public:
    SpawnContext(Registry &registry, EntityID entity, const AssetDatabase &assets, const ComponentDefs &defs)
        : registry_(registry), entity_(entity), assets_(assets), defs_(defs)
    {
    }

    Registry &registry() { return registry_; }
    EntityID entity() const { return entity_; }
    const AssetDatabase &assets() const { return assets_; }

    // Adds a T, replacing one the entity already has. As with Registry::add,
    // the reference is valid until the next add or remove of a T.
    template <typename T, typename... Args>
    T &add(Args &&...args)
    {
        return registry_.add<T>(entity_, std::forward<Args>(args)...);
    }

    // The entity's T, default-constructed only if it has none. For a component
    // that several definitions need (e.g. a velocity).
    template <typename T>
    T &ensure()
    {
        T *existing = registry_.get<T>(entity_);
        return existing ? *existing : registry_.add<T>(entity_);
    }

    // The definition of another component of the same entity, null if it has
    // none. Every definition is parsed before the first spawn function runs,
    // so this doesn't depend on registration order.
    template <typename TDef>
    const TDef *def() const
    {
        return defs_.find<TDef>();
    }

private:
    // References: the context lives inside one ComponentRegistry::spawn call,
    // whose arguments these are.
    Registry &registry_;
    EntityID entity_;
    const AssetDatabase &assets_;
    const ComponentDefs &defs_;
};

} // namespace engine
