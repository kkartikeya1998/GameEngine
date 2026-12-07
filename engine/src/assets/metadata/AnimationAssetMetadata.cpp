#include "engine/assets/metadata/AnimationAssetMetadata.h"

#include <algorithm>

#include "engine/utility/EngineExceptions.h"

AnimationAssetMetadata AnimationAssetMetadata::fromJson(const std::string &id, const nlohmann::json &entry)
{
    AnimationAssetMetadata meta;
    meta.name = id;
    meta.texturePath = entry.value("texture", "");
    meta.frameWidth = entry.value("frame_width", 0);
    meta.frameHeight = entry.value("frame_height", 0);
    meta.columns = entry.value("columns", 1);
    meta.frameDuration = entry.value("frame_duration", 0.1f);
    meta.loop = entry.value("loop", true);

    // Required. Missing it is a startup failure (finalize() runs at startup);
    // S18 moves this into a validator that reports the source file.
    auto found = entry.find("directions");
    if (found == entry.end() || !found->is_object())
        throw AssetLoadException("Animation '" + id + "': missing required object 'directions'");
    const nlohmann::json &directions = *found;
    for (auto it = directions.begin(); it != directions.end(); ++it)
    {
        AnimationDirectionData dir;
        dir.startIndex = it.value().value("start_index", 0);
        dir.frameCount = it.value().value("frame_count", 1);
        meta.directions.emplace(it.key(), dir);
    }
    return meta;
}

sf::IntRect AnimationAssetMetadata::frameRect(const std::string &direction, int frameIndex) const
{
    // Content guards (S18 validates these at load time): an unknown direction
    // falls back to "down", then to the first strip, then to frame 0; a
    // frame count or column count below 1 is treated as 1.
    AnimationDirectionData dir;
    auto it = directions.find(direction);
    if (it == directions.end())
        it = directions.find("down");
    if (it == directions.end())
        it = directions.begin();
    if (it != directions.end())
        dir = it->second;

    const int frameCount = std::max(1, dir.frameCount);
    const int cols = std::max(1, columns);
    const int frame = std::max(0, frameIndex);

    int clamped = loop ? frame % frameCount : std::min(frame, frameCount - 1);
    int linearIdx = dir.startIndex + clamped;
    int row = linearIdx / cols;
    int col = linearIdx % cols;

    return sf::IntRect{{col * frameWidth, row * frameHeight}, {frameWidth, frameHeight}};
}