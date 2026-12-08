#pragma once
#include "engine/ecs/Component.h"
#include "game/world/Traversal.h"

// Absence of this component means Walking-only — safe default for every
// entity that doesn't explicitly need Surf/Fly.
struct MovementCapabilityComponent : public Component {
    Traversal flags = Traversal::Walking;

    MovementCapabilityComponent() = default;
    explicit MovementCapabilityComponent(Traversal flags) : flags(flags) {}
};