#pragma once
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include "engine/assets/metadata/AssetMetadataName.h"
#include "external/json.hpp"

// Pure id->id mapping. No behavior, no rendering/collision data of its
// own — just says which asset ids a given entity type pulls from each
// component repository. The engine's own fields are typed; every other
// string-valued field is kept in `fields`, keyed by its JSON name, for the
// game's EntityFactory field builders (e.g. "interaction", "pmdAnimation").
struct ArchetypeDefinition : public AssetMetadataName
{
    std::optional<std::string> renderId;
    std::optional<std::string> collisionId;
    std::optional<std::string> animationId; // packed-strip assets (AnimationAssetMetadata)
    std::unordered_map<std::string, std::string> fields;

    // nullptr when the archetype doesn't have the field.
    const std::string *field(std::string_view name) const
    {
        auto it = fields.find(std::string(name));
        return it == fields.end() ? nullptr : &it->second;
    }

    static ArchetypeDefinition fromJson(const std::string &id, const nlohmann::json &entry);
};
