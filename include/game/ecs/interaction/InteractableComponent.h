#pragma once
#include "engine/ecs/Component.h"
#include <string>

struct InteractableComponent : public Component {
    std::string interactionId;
    // Which placement this is, e.g. "1/wild_pokemon/0" (MapSpawner): the same
    // every time the map loads, so one-shot interactions stay completed
    // (InteractionFlags, D31). Empty = not placed by a map: not tracked.
    std::string targetKey;
    InteractableComponent() = default;
    explicit InteractableComponent(std::string interactionId) : interactionId(std::move(interactionId)) {}
};