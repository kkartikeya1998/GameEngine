#pragma once
#include <string>

namespace engine
{
// ---------------------------------------------------------------------------
// AnimationComponent — which clip an entity plays and how far it is.
// AnimationSystem advances it (or, for a driven clip, picks the frame from its
// progress) and writes the frame into SpriteFrameComponent.
// ---------------------------------------------------------------------------
struct AnimationComponent {
    // The AnimationSet that currentAnimation names a clip of. Empty: the
    // sprite's asset id.
    std::string clipSet;
    std::string currentAnimation = "walk";
    int currentFrame = 0;
    float elapsed = 0.f;
    bool playing = true;
    bool finished = false; // true once a non-looping animation completes
    // Driven (drive): the frame comes from `progress`, not the clock, and
    // playing is false, so AnimationSystem doesn't advance it.
    bool driven = false;
    float progress = 0.f; // 0..1 of the clip's total duration, while driven

    AnimationComponent() = default;
    explicit AnimationComponent(std::string animation)
        : currentAnimation(std::move(animation)) {}

    // Plays the clip on the clock from its first frame, unless it is already
    // playing. A driven clip isn't (playing is false), so play hands it back
    // to the clock, from its first frame.
    void play(const std::string& animation) {
        if (currentAnimation == animation && playing) return;
        currentAnimation = animation;
        currentFrame = 0;
        elapsed = 0.f;
        playing = true;
        finished = false;
        driven = false;
    }

    // Shows the frame of the clip whose share of its total duration contains
    // `clipProgress` (clamped to 0..1; AnimationSet::Clip::frameAt), chosen
    // by AnimationSystem and not advanced by time. Call it again to move it.
    void drive(const std::string& animation, float clipProgress) {
        if (currentAnimation != animation) currentFrame = 0;
        currentAnimation = animation;
        progress = clipProgress < 0.f ? 0.f : (clipProgress > 1.f ? 1.f : clipProgress);
        elapsed = 0.f;
        playing = false;
        finished = false;
        driven = true;
    }
};

} // namespace engine
