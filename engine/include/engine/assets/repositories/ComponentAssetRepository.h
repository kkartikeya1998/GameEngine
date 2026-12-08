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
#include "external/json.hpp"

// One repository type, instantiated per asset-backed component metadata
// struct. Replaces TileRepository/MapObjectRepository/CharacterRepository
// as distinct classes — they were all doing this exact loop, keyed by a
// domain-specific metadata struct.
//
// Entries live in a vector in id order, with an id -> index map, so an
// AssetHandle<TMetadata> is an index into the vector. The repository never
// changes after construction, so handles and the pointers find() returns
// stay valid for its lifetime.
template <typename TMetadata>
class ComponentAssetRepository : public IAssetRepository
{
public:
    explicit ComponentAssetRepository(const nlohmann::json &section)
        : ComponentAssetRepository(section, [](const std::string &id, const nlohmann::json &entry)
                                   { return TMetadata::fromJson(id, entry); })
    {
    }

    // For metadata whose parsing needs context beyond (id, entry), e.g.
    // engine config. parse(id, entry) must return a TMetadata.
    template <typename Parser>
    ComponentAssetRepository(const nlohmann::json &section, Parser &&parse)
    {
        // nlohmann::json objects iterate in key order.
        for (auto it = section.begin(); it != section.end(); ++it)
            add(it.key(), parse(it.key(), it.value()));
    }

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
