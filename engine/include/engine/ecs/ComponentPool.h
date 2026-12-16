#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <type_traits>
#include <utility>
#include <vector>
#include "engine/ecs/EntityID.h"
#include "engine/utility/Assert.h"

namespace engine
{
// Polymorphic base so Registry can hold heterogeneous pools behind one
// container and still clean up on destroy() without knowing concrete types.
class IComponentPoolBase {
public:
    virtual ~IComponentPoolBase() = default;
    virtual void remove(EntityID id) = 0;
};

// Sparse set (S28, D38): components live in a dense array, next to a dense
// array of their owners' ids, in no particular order. A paged sparse index
// maps an entity index to its dense slot. Lookup is two array reads plus a
// generation check against the dense id, so a stale id misses.
//
// Pointer stability: a T* or T& from add/get is invalidated by any add or
// remove in the same pool (vector growth, swap-and-pop). Other pools don't
// affect it. Don't hold one across add/remove/destroy of the same type.
//
// One entry per entity index: the Registry removes an entity's components
// before its index is reused, so a pool never sees two generations of one
// index at once. add() on an index held by another generation replaces it.
template <typename T>
class ComponentPool : public IComponentPoolBase {
    static_assert(!std::is_polymorphic_v<T>, "components are plain data: no virtual functions, no polymorphic base");

public:
    static constexpr uint32_t kPageBits = 12;
    static constexpr uint32_t kPageSize = 1u << kPageBits; // 4096 indices per page

#ifndef NDEBUG
    // Marks the pool as being iterated (Registry::each, forEachId) while it
    // lives; add/remove on the pool then assert. Debug builds only (D38).
    class IterationScope {
    public:
        explicit IterationScope(const ComponentPool& pool) : pool_(pool) { ++pool_.iterating_; }
        ~IterationScope() { --pool_.iterating_; }
        IterationScope(const IterationScope&) = delete;
        IterationScope& operator=(const IterationScope&) = delete;

    private:
        const ComponentPool& pool_; // the scope lives inside a call on the pool, so the pool outlives it
    };
#else
    class IterationScope {
    public:
        explicit IterationScope(const ComponentPool&) {}
    };
#endif

    template <typename... Args>
    T& add(EntityID id, Args&&... args) {
        ENGINE_ASSERT_DEBUG(iterating_ == 0); // add during each over this pool (D37, D38)
        ENGINE_ASSERT_MSG(id.index != NullEntity.index, "ComponentPool::add on the null id");
        uint32_t& slot = sparseSlot(id.index);
        if (slot != kTombstone) {
            // insert_or_assign: same entity (or a stale generation of its index) gets a new value.
            ids_[slot] = id;
            data_[slot] = T(std::forward<Args>(args)...);
            return data_[slot];
        }
        data_.push_back(T(std::forward<Args>(args)...));
        ids_.push_back(id);
        slot = static_cast<uint32_t>(ids_.size() - 1);
        return data_.back();
    }

    T* get(EntityID id) {
        const uint32_t slot = find(id);
        return slot == kTombstone ? nullptr : &data_[slot];
    }

    const T* get(EntityID id) const {
        const uint32_t slot = find(id);
        return slot == kTombstone ? nullptr : &data_[slot];
    }

    bool has(EntityID id) const { return find(id) != kTombstone; }

    // Swap-and-pop: the last entry moves into the removed one's slot.
    void remove(EntityID id) override {
        ENGINE_ASSERT_DEBUG(iterating_ == 0); // remove/destroy during each over this pool (D37, D38)
        const uint32_t slot = find(id);
        if (slot == kTombstone)
            return;
        const uint32_t last = static_cast<uint32_t>(ids_.size() - 1);
        if (slot != last) {
            data_[slot] = std::move(data_[last]);
            ids_[slot] = ids_[last];
            *sparseEntry(ids_[slot].index) = slot;
        }
        data_.pop_back();
        ids_.pop_back();
        *sparseEntry(id.index) = kTombstone;
    }

    // Calls fn(EntityID) for every entity in the pool, in dense order. fn must
    // not add to or remove from this pool (asserted in debug builds).
    template <typename Fn>
    void forEachId(Fn&& fn) const {
        IterationScope scope(*this);
        for (std::size_t i = 0; i < ids_.size(); ++i)
            fn(ids_[i]);
    }

    std::size_t size() const { return ids_.size(); }

private:
    static constexpr uint32_t kTombstone = 0xFFFFFFFFu;
    using Page = std::unique_ptr<uint32_t[]>;

    // The sparse entry for an index, or nullptr if its page was never allocated.
    uint32_t* sparseEntry(uint32_t index) const {
        const std::size_t page = index >> kPageBits;
        if (page >= pages_.size() || !pages_[page])
            return nullptr;
        return &pages_[page][index & (kPageSize - 1)];
    }

    // The sparse entry for an index, allocating its page (all tombstones) if needed.
    uint32_t& sparseSlot(uint32_t index) {
        const std::size_t page = index >> kPageBits;
        if (page >= pages_.size())
            pages_.resize(page + 1);
        if (!pages_[page]) {
            pages_[page] = std::make_unique<uint32_t[]>(kPageSize);
            std::fill_n(pages_[page].get(), kPageSize, kTombstone);
        }
        return pages_[page][index & (kPageSize - 1)];
    }

    // The dense slot of id, or kTombstone if id (this generation) isn't here.
    uint32_t find(EntityID id) const {
        const uint32_t* entry = sparseEntry(id.index);
        if (!entry || *entry == kTombstone)
            return kTombstone;
        return ids_[*entry] == id ? *entry : kTombstone;
    }

    std::vector<Page> pages_;  // indexed by id.index >> kPageBits; null until an index in it is added
    std::vector<EntityID> ids_; // dense owners, parallel to data_
    std::vector<T> data_;       // dense components
#ifndef NDEBUG
    mutable int iterating_ = 0; // open IterationScopes
#endif
};

} // namespace engine
