#pragma once
#include "pokemon_rpg/world/Traversal.h"

namespace pokemon_rpg
{
// Absence of this component means Walking-only — safe default for every
// entity that doesn't explicitly need Surf/Fly.
struct MovementCapabilityComponent {
    Traversal flags = Traversal::Walking;

    MovementCapabilityComponent() = default;
    explicit MovementCapabilityComponent(Traversal flags) : flags(flags) {}
};

} // namespace pokemon_rpg
