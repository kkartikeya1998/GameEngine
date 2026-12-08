#pragma once

#include "engine/assets/AssetDatabase.h"
#include "engine/ecs/systems/AnimationSystem.h"
#include "game/content/metadata/PmdAnimationSetMetadata.h"
#include "game/content/metadata/PmdDirectionOrder.h"

// Plugs PMD-style sprite sheets (one row per direction, per-frame durations)
// into the engine's AnimationSystem. The clip set id is a PmdAnimation id
// (the archetype's pmdAnimation field, or the sprite id when unset). The returned resolver holds references
// into `assets`, which must outlive it (AssetDatabase is read-only after
// finalize(), so the clip references stay valid).
namespace PmdClipResolver
{
    inline ClipResolver make(const AssetDatabase &assets)
    {
        return [&assets](const std::string &clipSet, const std::string &animationName) -> std::optional<AnimationClip>
        {
            const auto *set = assets.find<PmdAnimationSetMetadata>(clipSet);
            if (!set)
                return std::nullopt;

            auto it = set->clips.find(animationName);
            if (it == set->clips.end())
                return std::nullopt;

            const PmdClipMetadata &pmd = it->second;
            AnimationClip clip;
            clip.texturePath = pmd.texturePath;
            clip.frameWidth = pmd.frameWidth;
            clip.loop = pmd.loop;
            clip.frameCountAt = [&pmd](Direction)
            { return pmd.frameCount; };
            // A frame without a duration (array shorter than frameCount)
            // reads as 0, which AnimationSystem treats as one frame per
            // update and logs once.
            clip.frameDurationAt = [&pmd](int frame)
            {
                return (frame >= 0 && static_cast<std::size_t>(frame) < pmd.frameDurations.size())
                           ? pmd.frameDurations[static_cast<std::size_t>(frame)]
                           : 0.f;
            };
            clip.frameRectAt = [&pmd](Direction dir, int frame)
            { return pmd.frameRect(PmdDirectionOrder::rowFor(dir), frame); };
            return clip;
        };
    }
}
