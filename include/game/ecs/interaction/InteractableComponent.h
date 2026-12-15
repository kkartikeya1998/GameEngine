#pragma once
#include <string>
#include <utility>
#include "game/ecs/interaction/TriggerContact.h"

struct InteractableComponent {
    // What starts the interaction (docs/assets/FORMAT.md §8.2).
    enum class Trigger
    {
        Press, // the interact key, in reach (InteractionSystem::Update)
        Touch  // the player walks into the box (InteractionSystem::UpdateTouch)
    };

    std::string interactionId;
    // Which placement this is, e.g. "route_1/bulbasaur_1" (SceneSpawner): the
    // same every time the scene loads, so one-shot interactions stay completed
    // (InteractionFlags, D44). Empty = not placed by a scene: not tracked.
    std::string targetKey;
    Trigger trigger = Trigger::Press;
    TriggerContact contact; // runtime: the enter rule of a Touch trigger
    InteractableComponent() = default;
    explicit InteractableComponent(std::string interactionId, Trigger trigger = Trigger::Press)
        : interactionId(std::move(interactionId)), trigger(trigger)
    {
    }
};
