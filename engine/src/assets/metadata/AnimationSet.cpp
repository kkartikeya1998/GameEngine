#include "engine/assets/metadata/AnimationSet.h"
#include <algorithm>
#include <format>
#include <optional>
#include <utility>
#include "engine/assets/metadata/ImageScale.h"

namespace engine
{
namespace
{
    constexpr float kTicksPerSecond = 60.f; // the unit of "durations"

    // Besides "down", which is required and stands in for a missing one.
    constexpr std::pair<std::string_view, Direction> kOtherStrips[] = {
        {"downRight", Direction::DOWN_RIGHT}, {"right", Direction::RIGHT},   {"upRight", Direction::UP_RIGHT},
        {"up", Direction::UP},                {"upLeft", Direction::UP_LEFT}, {"left", Direction::LEFT},
        {"downLeft", Direction::DOWN_LEFT}};

    bool hasKey(const JsonReader &in, std::string_view key)
    {
        const std::vector<std::string> keys = in.keys();
        return std::ranges::find(keys, key) != keys.end();
    }

    void readStrips(JsonReader &in, AnimationSet::Clip &clip)
    {
        clip.columns = in.required<int>("columns");
        JsonReader strips = in.child("strips");
        const int down = strips.required<int>("down");
        clip.firstFrames.fill(down);
        for (const auto &[name, direction] : kOtherStrips)
            clip.firstFrames[Rows8::rowFor(direction)] = strips.optional(name, down);
        strips.finish();
    }

    void readRows8(JsonReader &in, AnimationSet::Clip &clip)
    {
        enum class Layout
        {
            Rows8
        };
        (void)in.oneOf<Layout>("layout", {{"rows8", Layout::Rows8}}); // the only one so far
        clip.columns = clip.frameCount();
        for (int row = 0; row < Rows8::kRows; ++row)
            clip.firstFrames[row] = row * clip.columns;
    }

    AnimationSet::Clip readClip(JsonReader &in, const IAssetResolver &resolver)
    {
        AnimationSet::Clip clip;
        const std::string image = in.required<std::string>("image");
        clip.frameSize = in.vec2<int>("frame");
        clip.durations = in.required<std::vector<float>>("durations");
        clip.loop = in.optional("loop", clip.loop);
        clip.offset = in.vec2<float>("offset", clip.offset);
        const bool frameOffsets = in.contains("frameOffsets");
        if (frameOffsets)
            clip.frameOffsets = in.required<std::vector<Vec2f>>("frameOffsets");
        const bool strips = hasKey(in, "strips");
        if (strips)
            readStrips(in, clip);
        else
            readRows8(in, clip);
        if (!in.ok())
            return clip; // some values are placeholders; checking them would report nonsense

        if (const std::optional<std::string> problem = resolver.check(image))
            in.error("image", *problem);
        clip.imagePath = resolver.resolve(image).generic_string();

        if (clip.frameSize.x <= 0 || clip.frameSize.y <= 0)
            in.error("frame", "width and height must be > 0");
        if (clip.durations.empty())
            in.error("durations", "needs at least one frame");
        if (std::ranges::any_of(clip.durations, [](float ticks) { return !(ticks > 0.f); }))
            in.error("durations", "every duration must be > 0");
        if (frameOffsets && clip.frameOffsets.size() != clip.durations.size())
            in.error("frameOffsets", std::format("needs one offset per frame ({}), has {}", clip.durations.size(),
                                                 clip.frameOffsets.size()));
        if (strips && clip.columns <= 0)
            in.error("columns", "must be > 0");
        if (std::ranges::any_of(clip.firstFrames, [](int index) { return index < 0; }))
            in.error("strips", "every frame index must be >= 0");

        for (float &duration : clip.durations)
            duration /= kTicksPerSecond;
        return clip;
    }

    // A clip that says "copy", resolved once every other clip is read.
    struct Copy
    {
        std::string source;
        float speed = 1.f;
        bool valid = false;
    };

    Copy readCopy(JsonReader &in)
    {
        Copy copy;
        copy.source = in.required<std::string>("copy");
        copy.speed = in.optional("speed", copy.speed);
        copy.valid = in.ok();
        if (copy.valid && !(copy.speed > 0.f))
            in.error("speed", "must be > 0");
        return copy;
    }
}

float AnimationSet::Clip::duration(int frame) const
{
    return durations.at(std::clamp(frame, 0, frameCount() - 1));
}

float AnimationSet::Clip::startOf(int frame) const
{
    // Summed in the same order as frameAt, so the boundaries agree exactly.
    float total = 0.f;
    for (float seconds : durations)
        total += seconds;
    float start = 0.f;
    for (int k = 0; k < std::clamp(frame, 0, frameCount() - 1); ++k)
        start += durations[k];
    return total > 0.f ? start / total : 0.f;
}

int AnimationSet::Clip::frameAt(float progress) const
{
    const float clamped = std::clamp(progress, 0.f, 1.f);
    for (int k = 0; k + 1 < frameCount(); ++k)
        if (clamped < startOf(k + 1))
            return k;
    return std::max(0, frameCount() - 1);
}

IntRect AnimationSet::Clip::frameRect(Direction direction, int frame) const
{
    const int index = firstFrames[Rows8::rowFor(direction)] + std::clamp(frame, 0, frameCount() - 1);
    return IntRect{{index % columns * frameSize.x, index / columns * frameSize.y}, frameSize};
}

Vec2f AnimationSet::Clip::offsetOf(int frame) const
{
    if (frameOffsets.empty())
        return offset;
    return offset + frameOffsets.at(std::clamp(frame, 0, static_cast<int>(frameOffsets.size()) - 1));
}

AnimationSet AnimationSet::read(JsonReader &in, const IAssetResolver &resolver, int tileSize)
{
    AnimationSet set;
    set.pixelsPerTile = in.required<int>("pixelsPerTile");
    if (in.ok() && set.pixelsPerTile <= 0)
        in.error("pixelsPerTile", "must be > 0");
    set.scale = imageScale(set.pixelsPerTile, tileSize);

    std::map<std::string, Copy> copies;
    JsonReader clips = in.child("clips");
    for (const std::string &name : clips.keys())
    {
        JsonReader clip = clips.child(name);
        if (hasKey(clip, "copy"))
            copies.emplace(name, readCopy(clip));
        else
            set.clips.emplace(name, readClip(clip, resolver));
        clip.finish();
    }

    // Apart from `set.clips`, so a copy can't find another copy there: that
    // also rules out cycles.
    std::map<std::string, Clip> copied;
    for (const auto &[name, copy] : copies)
    {
        if (!copy.valid)
            continue;
        const auto source = set.clips.find(copy.source);
        if (copy.source == name)
            clips.error(name + ".copy", "a clip can't copy itself");
        else if (copies.contains(copy.source))
            clips.error(name + ".copy", std::format("'{}' is a copy too; name the clip it copies", copy.source));
        else if (source == set.clips.end())
            clips.error(name + ".copy", std::format("unknown clip '{}'", copy.source));
        else
        {
            Clip &clip = copied.emplace(name, source->second).first->second;
            for (float &duration : clip.durations)
                duration /= copy.speed;
            // AnimationSystem relies on durations above 0: it would never get past such a frame.
            if (std::ranges::any_of(clip.durations, [](float seconds) { return !(seconds > 0.f); }))
                clips.error(name + ".speed", "is too high");
        }
    }
    set.clips.merge(copied);
    return set;
}

} // namespace engine
