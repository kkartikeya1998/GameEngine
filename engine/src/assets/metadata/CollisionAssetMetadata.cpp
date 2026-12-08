#include "engine/assets/metadata/CollisionAssetMetadata.h"

#include <format>

CollisionAssetMetadata CollisionAssetMetadata::fromJson(const std::string &id, const nlohmann::json &entry)
{
    CollisionAssetMetadata meta;
    meta.name = id;
    meta.data.offsetX = entry.value("offset_x", 0.f);
    meta.data.offsetY = entry.value("offset_y", 0.f);
    meta.data.width = entry.value("width", 0.f);
    meta.data.height = entry.value("height", 0.f);
    meta.data.solid = entry.value("solid", true);
    return meta;
}

void CollisionAssetMetadata::validate(const CollisionAssetMetadata &meta, ValidationContext &ctx)
{
    if (!(meta.data.width >= 0.f) || !(meta.data.height >= 0.f)) // also rejects NaN
        ctx.error(std::format("width and height must be >= 0 (got {}x{})", meta.data.width, meta.data.height));
}
