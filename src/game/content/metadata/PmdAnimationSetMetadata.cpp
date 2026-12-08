#include "game/content/metadata/PmdAnimationSetMetadata.h"

#include <algorithm>
#include <format>
#include <string>
#include <vector>

void PmdAnimationSetMetadata::validate(const PmdAnimationSetMetadata &meta, ValidationContext &ctx)
{
    // Sorted, so the messages come out in a stable order.
    std::vector<std::string> names;
    for (const auto &[name, clip] : meta.clips)
        names.push_back(name);
    std::sort(names.begin(), names.end());

    for (const std::string &name : names)
    {
        const PmdClipMetadata &clip = meta.clips.at(name);
        if (clip.frameWidth <= 0 || clip.frameHeight <= 0)
            ctx.error(std::format("{}: frameWidth and frameHeight must be > 0 (got {}x{})", name, clip.frameWidth,
                                  clip.frameHeight));
        if (clip.frameCount <= 0)
            ctx.error(std::format("{}: frameCount must be > 0 (got {})", name, clip.frameCount));
        else if (clip.frameDurations.size() != static_cast<std::size_t>(clip.frameCount))
            ctx.error(std::format("{}: frameDurations has {} entries, frameCount is {}", name,
                                  clip.frameDurations.size(), clip.frameCount));
        for (std::size_t i = 0; i < clip.frameDurations.size(); ++i)
            if (!(clip.frameDurations[i] > 0.f)) // also rejects NaN
            {
                ctx.error(std::format("{}: frameDurations[{}] must be > 0", name, i));
                break; // one message per clip is enough
            }
    }
}
