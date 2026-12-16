#pragma once

#include <algorithm>
#include <memory>
#include <tuple>
#include <typeindex>
#include <unordered_map>
#include <vector>
#include "engine/ecs/EntityID.h"
#include "engine/ecs/ComponentPool.h"
#include "engine/logging/Logger.h"
#include "engine/utility/Assert.h"

namespace engine
{
// Queries:
// - each<A, B>(fn) calls fn(EntityID, A&, B&) for every entity that has all
//   of A and B, without allocating. It walks the smallest of the pools (the
//   first listed on a tie). fn may read and write any component and call
//   get/has, but must not create or destroy entities or add/remove components
//   of the queried types: that invalidates the iteration (asserted in debug
//   builds, D38).
// - collect<A, B>() returns the same entities as a vector snapshot. Use it
//   when the loop destroys entities or changes the queried pools.
// Both have const overloads (each passes const references).

class Registry {
public:
    EntityID create() {
        EntityID id;
        if (!freeList_.empty()) {
            uint32_t idx = freeList_.back();
            freeList_.pop_back();
            id = EntityID{idx, generations_[idx]};
        } else {
            generations_.push_back(0);
            id = EntityID{static_cast<uint32_t>(generations_.size() - 1), 0};
        }
        LOG_TRACE("Registry: created entity " + std::to_string(id.index) + " gen " + std::to_string(id.generation));
        return id;
    }

    void destroy(EntityID id) {
        if (!alive(id)) {
            LOG_TRACE("Registry: destroy() called on dead/invalid entity " + std::to_string(id.index));
            return;
        }
        generations_[id.index]++;
        freeList_.push_back(id.index);
        for (auto& [type, pool] : pools_)
            pool->remove(id);
        LOG_TRACE("Registry: destroyed entity " + std::to_string(id.index) + " (new gen " + std::to_string(generations_[id.index]) + ")");
    }

    // Called by World::loadMap between maps. Bumps every live generation so
    // any EntityID held from before this call reads as dead rather than
    // aliasing onto whatever gets created next, and drops every pool.
    void clear() {
        LOG_INFO("Registry: clear() — dropping " + std::to_string(pools_.size()) + " pools, " + std::to_string(generations_.size()) + " entity slots");
        for (uint32_t i = 0; i < generations_.size(); ++i)
            generations_[i]++;
        freeList_.clear();
        for (uint32_t i = 0; i < generations_.size(); ++i)
            freeList_.push_back(i);
        pools_.clear();
    }

    bool alive(EntityID id) const {
        return id.index < generations_.size() && generations_[id.index] == id.generation;
    }

    template <typename T, typename... Args>
    T& add(EntityID id, Args&&... args) {
        ENGINE_ASSERT_MSG(alive(id), "Registry::add on a dead or null entity");
        LOG_TRACE("Registry: add<" + std::string(typeid(T).name()) + "> to entity " + std::to_string(id.index));
        return pool<T>().add(id, std::forward<Args>(args)...);
    }

    template <typename T>
    T* get(EntityID id) {
        ComponentPool<T>* p = findPool<T>();
        return p ? p->get(id) : nullptr;
    }

    template <typename T>
    const T* get(EntityID id) const {
        const ComponentPool<T>* p = findPool<T>();
        return p ? p->get(id) : nullptr;
    }

    template <typename T>
    bool has(EntityID id) const {
        const ComponentPool<T>* p = findPool<T>();
        return p && p->has(id);
    }

    template <typename T>
    void remove(EntityID id) {
        auto it = pools_.find(std::type_index(typeid(T)));
        if (it != pools_.end()) {
            LOG_TRACE("Registry: remove<" + std::string(typeid(T).name()) + "> from entity " + std::to_string(id.index));
            it->second->remove(id);
        }
    }

    template <typename... Ts, typename Fn>
    void each(Fn&& fn) {
        eachIn<Ts...>(*this, fn);
    }

    template <typename... Ts, typename Fn>
    void each(Fn&& fn) const {
        eachIn<Ts...>(*this, fn);
    }

    template <typename... Ts>
    std::vector<EntityID> collect() const {
        std::vector<EntityID> result;
        each<Ts...>([&result](EntityID id, const Ts&...) { result.push_back(id); });
        return result;
    }

private:
    // Self is Registry or const Registry: one body for both each overloads.
    template <typename... Ts, typename Self, typename Fn>
    static void eachIn(Self& self, Fn& fn) {
        static_assert(sizeof...(Ts) > 0, "each/collect need at least one component type");
        std::apply([&fn](auto*... pools) {
            if (((pools == nullptr) || ...))
                return; // a type nobody has added yet: no entity matches
            // Debug builds: add/remove on any queried pool asserts until the walk ends (D38).
            [[maybe_unused]] std::tuple<typename std::remove_cvref_t<decltype(*pools)>::IterationScope...> scopes(*pools...);
            const std::size_t smallest = std::min({pools->size()...});
            bool walked = false;
            auto walk = [&](auto* driver) {
                if (walked || driver->size() != smallest)
                    return;
                walked = true;
                driver->forEachId([&](EntityID id) {
                    auto components = std::make_tuple(pools->get(id)...);
                    if (std::apply([](auto*... c) { return ((c != nullptr) && ...); }, components))
                        std::apply([&](auto*... c) { fn(id, *c...); }, components);
                });
            };
            (walk(pools), ...);
        }, std::make_tuple(self.template findPool<Ts>()...));
    }

    template <typename T>
    ComponentPool<T>* findPool() {
        auto it = pools_.find(std::type_index(typeid(T)));
        return it == pools_.end() ? nullptr : static_cast<ComponentPool<T>*>(it->second.get());
    }

    template <typename T>
    const ComponentPool<T>* findPool() const {
        auto it = pools_.find(std::type_index(typeid(T)));
        return it == pools_.end() ? nullptr : static_cast<const ComponentPool<T>*>(it->second.get());
    }

    template <typename T>
    ComponentPool<T>& pool() {
        auto key = std::type_index(typeid(T));
        auto it = pools_.find(key);
        if (it == pools_.end())
            it = pools_.emplace(key, std::make_unique<ComponentPool<T>>()).first;
        return static_cast<ComponentPool<T>&>(*it->second);
    }

    std::vector<uint32_t> generations_;
    std::vector<uint32_t> freeList_;
    std::unordered_map<std::type_index, std::unique_ptr<IComponentPoolBase>> pools_;
};

} // namespace engine
