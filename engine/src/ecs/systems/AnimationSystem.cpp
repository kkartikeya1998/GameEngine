#include "engine/ecs/systems/AnimationSystem.h"

#include "engine/assets/metadata/DirectionNaming.h"
#include "engine/logging/Logger.h"

namespace engine
{
void AnimationSystem::update(Registry &registry, float dt)
{
    registry.each<AnimationComponent, SpriteFrameComponent, SpriteAssetComponent>(
        [this, &registry, dt](EntityID id, AnimationComponent &animation, SpriteFrameComponent &frame,
                              const SpriteAssetComponent &spriteAsset)
    { play(registry, id, animation, frame, spriteAsset, dt); });
}

void AnimationSystem::updateOne(Registry &registry, EntityID id, float dt)
{
    auto *animation = registry.get<AnimationComponent>(id);
    auto *frame = registry.get<SpriteFrameComponent>(id);
    const auto *spriteAsset = registry.get<SpriteAssetComponent>(id);
    if (animation && frame && spriteAsset)
        play(registry, id, *animation, *frame, *spriteAsset, dt);
}

void AnimationSystem::play(const Registry &registry, EntityID id, AnimationComponent &animation,
                           SpriteFrameComponent &frame, const SpriteAssetComponent &spriteAsset, float dt)
{
    // Something that never turns (an animated prop) has no direction.
    const auto *direction = registry.get<DirectionComponent>(id);
    const Direction facing = direction ? direction->facing : Direction::DOWN;
    const std::string &clipSet = clipSetOf(animation, spriteAsset);

    const AnimationSet::Clip *clip = findClip(clipSet, animation.currentAnimation);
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

    if (animation.driven)
        animation.currentFrame = clip->frameAt(animation.progress);
    else
        advance(animation, dt, *clip);
    writeSpriteFrame(frame, animation, *clip, facing);
}

const AnimationSet::Clip *AnimationSystem::clipOf(const Registry &registry, EntityID id,
                                                  const std::string &animationName) const
{
    const auto *animation = registry.get<AnimationComponent>(id);
    const auto *sprite = registry.get<SpriteAssetComponent>(id);
    if (!animation || !sprite)
        return nullptr;
    return findClip(clipSetOf(*animation, *sprite), animationName);
}

const std::string &AnimationSystem::clipSetOf(const AnimationComponent &animation, const SpriteAssetComponent &sprite)
{
    return animation.clipSet.empty() ? sprite.assetId : animation.clipSet;
}

const AnimationSet::Clip *AnimationSystem::findClip(const std::string &clipSet, const std::string &animationName) const
{
    const AnimationSet *set = assets_.find<AnimationSet>(clipSet);
    if (!set)
        return nullptr;
    const auto found = set->clips.find(animationName);
    return found == set->clips.end() ? nullptr : &found->second;
}

void AnimationSystem::advance(AnimationComponent &animation, float dt, const AnimationSet::Clip &clip)
{
    if (!animation.playing || animation.finished)
        return;

    animation.elapsed += dt;

    // Ends: AnimationSet::read only accepts clips with frames that last longer than 0.
    while (animation.elapsed >= clip.duration(animation.currentFrame))
    {
        animation.elapsed -= clip.duration(animation.currentFrame);
        if (++animation.currentFrame < clip.frameCount())
            continue;
        if (!clip.loop)
        {
            animation.currentFrame = clip.frameCount() - 1;
            animation.finished = true;
            animation.playing = false;
            return;
        }
        animation.currentFrame = 0;
    }
}

void AnimationSystem::writeSpriteFrame(SpriteFrameComponent &frame, const AnimationComponent &animation,
                                       const AnimationSet::Clip &clip, Direction facing)
{
    // Debug/lookup name only; the asset id lives on SpriteAssetComponent.
    frame.name = "_" + animation.currentAnimation + "_" + toString(facing) + "_" + std::to_string(animation.currentFrame);
    frame.texturePath = clip.imagePath;
    frame.textureRect = clip.frameRect(facing, animation.currentFrame);
    frame.sourceTileSize = clip.frameSize.x;
    frame.offset = clip.offsetOf(animation.currentFrame);
}

} // namespace engine
