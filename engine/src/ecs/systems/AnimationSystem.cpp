#include "engine/ecs/systems/AnimationSystem.h"

#include "engine/assets/metadata/DirectionNaming.h"
#include "engine/logging/Logger.h"

AnimationSystem::AnimationSystem(const AssetDatabase &assets, ClipResolver customResolver)
    : assets_(assets), customResolver_(std::move(customResolver))
{
}

void AnimationSystem::update(Registry &registry, float dt)
{
    for (EntityID id : registry.view<AnimationComponent, SpriteFrameComponent, DirectionComponent>())
    {
        const auto *asset = registry.get<SpriteAssetComponent>(id);
        if (!asset)
            continue;

        auto &frame = *registry.get<SpriteFrameComponent>(id);
        auto &animation = *registry.get<AnimationComponent>(id);
        const Direction facing = registry.get<DirectionComponent>(id)->facing;

        auto clip = resolveClip(asset->assetId, animation.currentAnimation);
        if (!clip)
        {
            std::string warnKey = asset->assetId + "_" + animation.currentAnimation;
            if (warnedMissingClips_.insert(warnKey).second)
            {
                LOG_WARNING("AnimationSystem: no clip '" + animation.currentAnimation +
                            "' for asset '" + asset->assetId + "' — entity frame will freeze until this is fixed");
            }
            continue;
        }

        advance(animation, dt, *clip, facing);
        writeSpriteFrame(frame, animation, *clip, facing);
    }
}

std::optional<AnimationClip> AnimationSystem::resolveClip(const std::string &assetId,
                                                          const std::string &animationName) const
{
    if (customResolver_)
    {
        if (auto clip = customResolver_(assetId, animationName))
            return clip;
    }
    return resolvePackedStrip(assetId, animationName);
}

std::optional<AnimationClip> AnimationSystem::resolvePackedStrip(const std::string &assetId,
                                                                 const std::string &animationName) const
{
    const AnimationAssetMetadata *anim = assets_.findAnimation(assetId + "_" + animationName);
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

void AnimationSystem::advance(AnimationComponent &animation, float dt, const AnimationClip &clip, Direction facing)
{
    if (!animation.playing || animation.finished)
        return;

    int frameCount = clip.frameCountAt(facing);
    animation.elapsed += dt;

    while (animation.elapsed >= clip.frameDurationAt(animation.currentFrame))
    {
        animation.elapsed -= clip.frameDurationAt(animation.currentFrame);
        animation.currentFrame++;

        if (animation.currentFrame >= frameCount)
        {
            if (clip.loop)
            {
                animation.currentFrame = 0;
            }
            else
            {
                animation.currentFrame = frameCount - 1;
                animation.finished = true;
                animation.playing = false;
                break;
            }
        }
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
