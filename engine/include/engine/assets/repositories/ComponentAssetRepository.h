#pragma once
#include <algorithm>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>
#include "engine/assets/AssetHandle.h"
#include "engine/assets/repositories/IAssetRepository.h"
#include "engine/utility/Assert.h"

namespace engine
{
// The read-only store of one asset section: one instantiation per metadata
// struct, built by AssetDatabase::finalize from the parsed, validated entries.
//
// Entries live in a vector in id order, with an id -> index map, so an
// AssetHandle<TMetadata> is an index into the vector. The repository never
// changes after construction, so handles and the pointers find() returns
// stay valid for its lifetime.
template <typename TMetadata>
class ComponentAssetRepository : public IAssetRepository
{
public:
    // Already parsed entries (AssetDatabase::finalize parses and validates first).
    explicit ComponentAssetRepository(std::unordered_map<std::string, TMetadata> metadata)
    {
        std::vector<std::string> ids;
        ids.reserve(metadata.size());
        for (const auto &[id, meta] : metadata)
            ids.push_back(id);
        std::sort(ids.begin(), ids.end());
        for (const std::string &id : ids)
            add(id, std::move(metadata.at(id)));
    }

    const TMetadata *find(const std::string &id) const
    {
        auto it = index_.find(id);
        return it == index_.end() ? nullptr : &entries_[it->second];
    }

    // Invalid when the id is unknown.
    AssetHandle<TMetadata> handle(const std::string &id) const
    {
        auto it = index_.find(id);
        return it == index_.end() ? AssetHandle<TMetadata>{} : AssetHandle<TMetadata>{it->second};
    }

    // `handle` must be valid and come from this repository.
    const TMetadata &get(AssetHandle<TMetadata> handle) const
    {
        ENGINE_ASSERT_MSG(handle.index < entries_.size(), "ComponentAssetRepository: invalid asset handle");
        return entries_[handle.index];
    }

    // The id `handle` was made from; `handle` must be valid and come from this repository.
    const std::string &idOf(AssetHandle<TMetadata> handle) const
    {
        ENGINE_ASSERT_MSG(handle.index < ids_.size(), "ComponentAssetRepository: invalid asset handle");
        return ids_[handle.index];
    }

    std::size_t size() const { return entries_.size(); }

    // Calls fn(id, metadata) for every entry, in id order. For checks that
    // need every entry of a kind at once (validators see only their own).
    template <typename Fn>
    void forEach(Fn &&fn) const
    {
        for (std::size_t i = 0; i < entries_.size(); ++i)
            fn(static_cast<const std::string &>(ids_[i]), static_cast<const TMetadata &>(entries_[i]));
    }

private:
    void add(const std::string &id, TMetadata meta)
    {
        index_.emplace(id, static_cast<std::uint32_t>(entries_.size()));
        entries_.push_back(std::move(meta));
        ids_.push_back(id);
    }

    std::vector<TMetadata> entries_;
    std::vector<std::string> ids_; // ids_[i] is the id of entries_[i]
    std::unordered_map<std::string, std::uint32_t> index_;
};

} // namespace engine
