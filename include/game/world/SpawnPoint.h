#pragma once

// Where the player appears on a map, in world pixels.
struct SpawnPoint
{
    float x = 0.f;
    float y = 0.f;
};

// Used when neither the map change nor the map JSON names a spawn (D23).
inline constexpr SpawnPoint kFallbackSpawn{200.f, 800.f};
