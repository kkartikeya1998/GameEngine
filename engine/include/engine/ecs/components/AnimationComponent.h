#pragma once
#include <string>

// ---------------------------------------------------------------------------
// AnimationComponent — which clip an entity plays and how far it is.
// AnimationSystem advances it and writes the frame into SpriteFrameComponent.
// ---------------------------------------------------------------------------
struct AnimationComponent {
    // The AnimationSet that currentAnimation names a clip of. For entities
    // made from an archetype: its animation field, or a game field such as a
    // PMD set id. Empty: the sprite's asset id.
    std::string clipSet;
    std::string currentAnimation = "walk";
    int currentFrame = 0;
    float elapsed = 0.f;
    bool playing = true;
    bool finished = false; // true once a non-looping animation completes

    AnimationComponent() = default;
    explicit AnimationComponent(std::string animation)
        : currentAnimation(std::move(animation)) {}

    void play(const std::string& animation) {
        if (currentAnimation == animation && playing) return;
        currentAnimation = animation;
        currentFrame = 0;
        elapsed = 0.f;
        playing = true;
        finished = false;
    }
};