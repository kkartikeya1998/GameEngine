#pragma once

// Marks an overworld entity as a wild Pokemon encounter. Deliberately
// just id+level: whatever a battle needs is built from them when one
// starts, so species and level live in exactly one place.
struct WildSpawnComponent {
    int speciesId = 0;
    int level = 1;

    WildSpawnComponent() = default;
    WildSpawnComponent(int speciesId, int level)
        : speciesId(speciesId), level(level) {}
};