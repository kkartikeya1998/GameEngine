#pragma once
#include "engine/assets/metadata/AssetMetadataName.h"
#include "engine/assets/metadata/CollisionData.h"
#include "external/json.hpp"

struct CollisionAssetMetadata : public AssetMetadataName {
    CollisionData data;

    static CollisionAssetMetadata fromJson(const std::string& id, const nlohmann::json& entry);
};