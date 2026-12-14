#pragma once

#include <functional>
#include <optional>
#include <string>
#include <unordered_set>

#include "engine/math/Rect.h"

#include "engine/assets/AssetDatabase.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/AnimationComponent.h"
#include "engine/ecs/components/DirectionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/SpriteFrameComponent.h"

// A clip reduced to what playback needs, independent of the sheet format
// it came from. frameCountAt/frameRectAt take a Direction because a clip
// may lay out a different strip per facing.
struct AnimationClip
{
    std::string texturePath;
    int frameWidth = 0;
    bool loop = true;
    std::function<int(Direction)> frameCountAt;
    std::function<float(int frame)> frameDurationAt;
    std::function<IntRect(Direction, int frame)> frameRectAt;
};

// Resolves (clip set id, animation name) to a clip, or nullopt if this
// resolver doesn't know it. Lets a game plug in its own sheet formats. Only
// for entities made from archetypes; AnimationSet replaces it (A09).
using ClipResolver = std::function<std::optional<AnimationClip>(const std::string &clipSet,
                                                                const std::string &animationName)>;

// ---------------------------------------------------------------------------
// AnimationSystem — advances AnimationComponent playback and writes the
// current frame into SpriteFrameComponent, for every entity with
// Animation + SpriteFrame + Direction (+ SpriteAsset).
//
// Clips are looked up in the entity's clip set (AnimationComponent::clipSet,
// or the sprite's asset id when that is empty). If that names an AnimationSet,
// only its clips count. Otherwise (entities made from archetypes) the optional
// custom resolver is asked first, then the packed-strip AnimationAssetMetadata
// ("<clipSet>_<animation>").
// Which animation should play (AnimationComponent::play) is decided by the
// game before update() runs.
// ---------------------------------------------------------------------------
class AnimationSystem
{
public:
    explicit AnimationSystem(const AssetDatabase &assets, ClipResolver customResolver = {});

    void update(Registry &registry, float dt);

private:
    std::optional<AnimationClip> resolveClip(const std::string &clipSet, const std::string &animationName) const;
    static std::optional<AnimationClip> resolveSetClip(const AnimationSet &set, const std::string &animationName);
    std::optional<AnimationClip> resolvePackedStrip(const std::string &clipSet, const std::string &animationName) const;

    // A clip whose duration for the current frame is <= 0 (or not a number)
    // advances one frame per update instead of looping forever, and is
    // logged once per "<clipSet>_<animation>".
    void advance(AnimationComponent &animation, float dt, const AnimationClip &clip, Direction facing,
                 const std::string &clipSet);
    static void writeSpriteFrame(SpriteFrameComponent &frame, const AnimationComponent &animation,
                                 const AnimationClip &clip, Direction facing);

    const AssetDatabase &assets_;
    ClipResolver customResolver_;
    std::unordered_set<std::string> warnedMissingClips_;
    std::unordered_set<std::string> warnedBadDurations_;
};
