#include "engine/ecs/systems/AnimationSystem.h"

#include "engine/assets/metadata/DirectionNaming.h"
#include "engine/logging/Logger.h"

#include <algorithm>

AnimationSystem::AnimationSystem(const AssetDatabase &assets, ClipResolver customResolver)
    : assets_(assets), customResolver_(std::move(customResolver))
{
}

void AnimationSystem::update(Registry &registry, float dt)
{
    registry.each<AnimationComponent, SpriteFrameComponent, SpriteAssetComponent>(
        [this, &registry, dt](EntityID id, AnimationComponent &animation, SpriteFrameComponent &frame,
                              const SpriteAssetComponent &spriteAsset)
    {
        const auto *asset = &spriteAsset;
        // Something that never turns (an animated prop) has no direction.
        const auto *direction = registry.get<DirectionComponent>(id);
        const Direction facing = direction ? direction->facing : Direction::DOWN;
        const std::string &clipSet = animation.clipSet.empty() ? asset->assetId : animation.clipSet;

        auto clip = resolveClip(clipSet, animation.currentAnimation);
        if (!clip)
        {
            std::string warnKey = clipSet + "_" + animation.currentAnimation;
            if (warnedMissingClips_.insert(warnKey).second)
            {
                LOG_WARNING("AnimationSystem: no clip '" + animation.currentAnimation +
                            "' in clip set '" + clipSet + "' — entity frame will freeze until this is fixed");
            }
            return;
        }

        advance(animation, dt, *clip, facing, clipSet);
        writeSpriteFrame(frame, animation, *clip, facing);
    });
}

std::optional<AnimationClip> AnimationSystem::resolveClip(const std::string &clipSet,
                                                          const std::string &animationName) const
{
    if (const AnimationSet *set = assets_.find<AnimationSet>(clipSet))
        return resolveSetClip(*set, animationName);
    if (customResolver_)
    {
        if (auto clip = customResolver_(clipSet, animationName))
            return clip;
    }
    return resolvePackedStrip(clipSet, animationName);
}

std::optional<AnimationClip> AnimationSystem::resolveSetClip(const AnimationSet &set, const std::string &animationName)
{
    const auto found = set.clips.find(animationName);
    if (found == set.clips.end())
        return std::nullopt;

    const AnimationSet::Clip &source = found->second; // lives as long as the asset database
    AnimationClip clip;
    clip.texturePath = source.imagePath;
    clip.frameWidth = source.frameSize.x;
    clip.loop = source.loop;
    clip.frameCountAt = [&source](Direction) { return source.frameCount(); };
    clip.frameDurationAt = [&source](int frame) { return source.duration(frame); };
    clip.frameRectAt = [&source](Direction direction, int frame) { return source.frameRect(direction, frame); };
    return clip;
}

std::optional<AnimationClip> AnimationSystem::resolvePackedStrip(const std::string &clipSet,
                                                                 const std::string &animationName) const
{
    const AnimationAssetMetadata *anim = assets_.findAnimation(clipSet + "_" + animationName);
    if (!anim)
        return std::nullopt;

    AnimationClip clip;
    clip.texturePath = anim->texturePath;
    clip.frameWidth = anim->frameWidth;
    clip.loop = anim->loop;
    clip.frameCountAt = [anim](Direction dir)
    {
        auto it = anim->directions.find(toString(dir));
        return it != anim->directions.end() ? it->second.frameCount : 1;
    };
    clip.frameDurationAt = [anim](int)
    { return anim->frameDuration; };
    clip.frameRectAt = [anim](Direction dir, int frame)
    { return anim->frameRect(toString(dir), frame); };
    return clip;
}

void AnimationSystem::advance(AnimationComponent &animation, float dt, const AnimationClip &clip, Direction facing,
                             const std::string &clipSet)
{
    if (!animation.playing || animation.finished)
        return;

    // Content guard: a clip with no frames still has one to show.
    const int frameCount = std::max(1, clip.frameCountAt(facing));

    // Moves to the next frame. Returns false once a non-looping clip finishes.
    auto stepFrame = [&]() -> bool
    {
        animation.currentFrame++;
        if (animation.currentFrame < frameCount)
            return true;
        if (clip.loop)
        {
            animation.currentFrame = 0;
            return true;
        }
        animation.currentFrame = frameCount - 1;
        animation.finished = true;
        animation.playing = false;
        return false;
    };

    animation.elapsed += dt;

    while (true)
    {
        const float duration = clip.frameDurationAt(animation.currentFrame);
        if (!(duration > 0.f))
        {
            // Bad content (zero, negative, NaN or missing duration) would
            // never drain `elapsed`. Treat it as one frame per update.
            const std::string clipKey = clipSet + "_" + animation.currentAnimation;
            if (warnedBadDurations_.insert(clipKey).second)
                LOG_WARNING("AnimationSystem: clip '" + clipKey + "' has a frame duration <= 0 (frame " +
                            std::to_string(animation.currentFrame) + ") — advancing one frame per update");
            animation.elapsed = 0.f;
            stepFrame();
            return;
        }

        if (animation.elapsed < duration)
            return;

        animation.elapsed -= duration;
        if (!stepFrame())
            return;
    }
}

void AnimationSystem::writeSpriteFrame(SpriteFrameComponent &frame, const AnimationComponent &animation,
                                       const AnimationClip &clip, Direction facing)
{
    // Debug/lookup name only; the asset id lives on SpriteAssetComponent.
    frame.name = "_" + animation.currentAnimation + "_" + toString(facing) + "_" + std::to_string(animation.currentFrame);
    frame.texturePath = clip.texturePath;
    frame.textureRect = clip.frameRectAt(facing, animation.currentFrame);
    frame.sourceTileSize = clip.frameWidth;
}
