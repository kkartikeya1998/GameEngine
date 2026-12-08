#pragma once

#include <type_traits>
#include <unordered_map>
#include "engine/ecs/EntityID.h"

// Polymorphic base so Registry can hold heterogeneous pools behind one
// container and still clean up on destroy() without knowing concrete types.
class IComponentPoolBase {
public:
    virtual ~IComponentPoolBase() = default;
    virtual void remove(EntityID id) = 0;
};

template <typename T>
class ComponentPool : public IComponentPoolBase {
    static_assert(!std::is_polymorphic_v<T>, "components are plain data: no virtual functions, no polymorphic base");

public:
    template <typename... Args>
    T& add(EntityID id, Args&&... args) {
        auto [it, _] = data_.insert_or_assign(id, T(std::forward<Args>(args)...));
        return it->second;
    }

    T* get(EntityID id) {
        auto it = data_.find(id);
        return it == data_.end() ? nullptr : &it->second;
    }

    const T* get(EntityID id) const {
        auto it = data_.find(id);
        return it == data_.end() ? nullptr : &it->second;
    }

    bool has(EntityID id) const { return data_.count(id) != 0; }
    void remove(EntityID id) override { data_.erase(id); }

    // Calls fn(EntityID) for every entity in the pool. fn must not add to or
    // remove from this pool (Registry::each documents the rule).
    template <typename Fn>
    void forEachId(Fn&& fn) const {
        for (const auto& entry : data_)
            fn(entry.first);
    }

    std::size_t size() const { return data_.size(); }

private:
    std::unordered_map<EntityID, T, EntityIDHash> data_;
};
