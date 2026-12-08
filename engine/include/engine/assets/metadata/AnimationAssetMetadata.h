#pragma once
#include <string>
#include <unordered_map>
#include <ostream>
#include "engine/math/Rect.h"
#include "engine/assets/metadata/AssetMetadataName.h"
#include "engine/assets/ValidationContext.h"
#include "external/json.hpp"

struct AnimationDirectionData
{
    int startIndex = 0;
    int frameCount = 1;
};

struct AnimationAssetMetadata : public AssetMetadataName
{
    std::string texturePath;
    int frameWidth = 0;
    int frameHeight = 0;
    int columns = 1;
    float frameDuration = 0.1f;
    bool loop = true;
    std::unordered_map<std::string, AnimationDirectionData> directions;

    static AnimationAssetMetadata fromJson(const std::string &id, const nlohmann::json &entry);
    // frame_duration > 0, frame sizes and columns > 0, a "down" strip, and
    // per strip frame_count > 0 and start_index >= 0.
    static void validate(const AnimationAssetMetadata &meta, ValidationContext &ctx);
    IntRect frameRect(const std::string &direction, int frameIndex) const;
};

inline std::ostream &operator<<(std::ostream &os, const AnimationAssetMetadata &m)
{
    os << "{ texturePath=" << m.texturePath
       << ", frameWidth=" << m.frameWidth
       << ", frameHeight=" << m.frameHeight
       << ", columns=" << m.columns
       << ", frameDuration=" << m.frameDuration
       << ", loop=" << (m.loop ? "true" : "false")
       << ", directions=" << m.directions.size()
       << " }";
    return os;
}