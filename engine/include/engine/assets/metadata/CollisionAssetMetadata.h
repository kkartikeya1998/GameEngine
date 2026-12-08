#pragma once
#include "engine/assets/metadata/AssetMetadataName.h"
#include "engine/assets/metadata/CollisionData.h"
#include "engine/assets/ValidationContext.h"
#include "external/json.hpp"

struct CollisionAssetMetadata : public AssetMetadataName {
    CollisionData data;

    static CollisionAssetMetadata fromJson(const std::string& id, const nlohmann::json& entry);

    // width, height >= 0 (a 0x0 box never collides).
    static void validate(const CollisionAssetMetadata& meta, ValidationContext& ctx);
};