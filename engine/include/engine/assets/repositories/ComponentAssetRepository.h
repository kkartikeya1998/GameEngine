#pragma once
#include <algorithm>
#include <cstdint>
#include <sstream>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>
#include "engine/assets/AssetHandle.h"
#include "engine/assets/repositories/IAssetRepository.h"
#include "engine/utility/Assert.h"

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

    std::size_t size() const { return entries_.size(); }

    std::string debugString() const
    {
        std::ostringstream oss;
        for (const auto &[id, index] : index_)
        {
            oss << id << " => " << entries_[index] << '\n';
        }
        return oss.str();
    }

private:
    void add(const std::string &id, TMetadata meta)
    {
        index_.emplace(id, static_cast<std::uint32_t>(entries_.size()));
        entries_.push_back(std::move(meta));
    }

    std::vector<TMetadata> entries_;
    std::unordered_map<std::string, std::uint32_t> index_;
};
