#pragma once

#include <string>
#include <unordered_set>

#include "engine/assets/AssetDatabase.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/AnimationComponent.h"
#include "engine/ecs/components/DirectionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/SpriteFrameComponent.h"

namespace engine
{
// ---------------------------------------------------------------------------
// AnimationSystem — advances AnimationComponent playback and writes the
// current frame (its image, rect and offset) into SpriteFrameComponent, for
// every entity with Animation + SpriteFrame + SpriteAsset. One without a
// direction faces down. A driven clip (AnimationComponent::drive) isn't
// advanced: its frame is the clip's frameAt(progress).
//
// Clips come from the AnimationSet that AnimationComponent::clipSet names (the
// sprite's asset id when that is empty). A missing clip is logged once and
// leaves the frame as it is.
// Which animation should play (AnimationComponent::play) is decided by the
// game before update() runs.
// ---------------------------------------------------------------------------
class AnimationSystem
{
public:
    explicit AnimationSystem(const AssetDatabase &assets) : assets_(assets) {}

    void update(Registry &registry, float dt);

    // The same for one entity; nothing if it lacks one of the components.
    void updateOne(Registry &registry, EntityID id, float dt);

    // The clip `animationName` of the set the entity's AnimationComponent
    // plays from (as update looks it up), or null: no such clip or set, or
    // the entity lacks an AnimationComponent or a SpriteAssetComponent. Logs
    // nothing, so a caller can check for an optional clip.
    const AnimationSet::Clip *clipOf(const Registry &registry, EntityID id, const std::string &animationName) const;

private:
    void play(const Registry &registry, EntityID id, AnimationComponent &animation, SpriteFrameComponent &frame,
              const SpriteAssetComponent &spriteAsset, float dt);
    static const std::string &clipSetOf(const AnimationComponent &animation, const SpriteAssetComponent &sprite);
    const AnimationSet::Clip *findClip(const std::string &clipSet, const std::string &animationName) const;
    static void advance(AnimationComponent &animation, float dt, const AnimationSet::Clip &clip);
    static void writeSpriteFrame(SpriteFrameComponent &frame, const AnimationComponent &animation,
                                 const AnimationSet::Clip &clip, Direction facing);

    const AssetDatabase &assets_;
    std::unordered_set<std::string> warnedMissingClips_;
};

} // namespace engine
