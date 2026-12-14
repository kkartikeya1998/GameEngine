#pragma once
#include <string>

struct InteractableComponent {
    std::string interactionId;
    // Which placement this is, e.g. "route_1/bulbasaur_1" (SceneSpawner): the
    // same every time the scene loads, so one-shot interactions stay completed
    // (InteractionFlags, D44). Empty = not placed by a scene: not tracked.
    std::string targetKey;
    InteractableComponent() = default;
    explicit InteractableComponent(std::string interactionId) : interactionId(std::move(interactionId)) {}
};