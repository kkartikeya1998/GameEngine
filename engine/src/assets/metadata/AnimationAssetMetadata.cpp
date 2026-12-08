#include "engine/assets/metadata/AnimationAssetMetadata.h"

#include <algorithm>
#include <format>
#include <string>
#include <vector>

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

    // Required. finalize() turns the exception into a "<file>:<id>" error.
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
    // Content guards (validate() rejects these at load time; D28 keeps the
    // guards for metadata built in code): an unknown direction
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
void AnimationAssetMetadata::validate(const AnimationAssetMetadata &meta, ValidationContext &ctx)
{
    if (!(meta.frameDuration > 0.f)) // also rejects NaN
        ctx.error(std::format("frame_duration must be > 0 (got {})", meta.frameDuration));
    if (meta.frameWidth <= 0 || meta.frameHeight <= 0)
        ctx.error(std::format("frame_width and frame_height must be > 0 (got {}x{})", meta.frameWidth,
                              meta.frameHeight));
    if (meta.columns <= 0)
        ctx.error(std::format("columns must be > 0 (got {})", meta.columns));
    if (!meta.directions.contains("down"))
        ctx.error("directions must include \"down\" (the fallback strip)");

    // Sorted, so the messages come out in a stable order.
    std::vector<std::string> names;
    for (const auto &[name, dir] : meta.directions)
        names.push_back(name);
    std::sort(names.begin(), names.end());
    for (const std::string &name : names)
    {
        const AnimationDirectionData &dir = meta.directions.at(name);
        if (dir.frameCount <= 0)
            ctx.error(std::format("directions.{}.frame_count must be > 0 (got {})", name, dir.frameCount));
        if (dir.startIndex < 0)
            ctx.error(std::format("directions.{}.start_index must be >= 0 (got {})", name, dir.startIndex));
    }
}
