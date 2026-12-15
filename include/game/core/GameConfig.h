#pragma once

#include <cstdint>
#include <string>

// Battle tuning (D54).
struct BattleConfig
{
    // The player flees when farther than this from the opponent (tiles,
    // position to position).
    float fleeDistance = 6.f;
};

// ---------------------------------------------------------------------------
// GameConfig — the single source of the game's tuning values: tile size,
// resolution, the random seed and the battle's tuning. Speeds and health
// are in the prefabs. Built once by PokemonGame, which
// derives EngineConfig from it, and handed to everything else as
// `const GameConfig&` (GameContext::config) or as explicit arguments to
// free-function systems.
//
// D2: the window is a real 16:9 (1024x576). The visible tile counts are
// derived from the resolution as floats, so the view is 8 x 4.5 tiles.
// ---------------------------------------------------------------------------
struct GameConfig
{
    std::string windowTitle = "Pokemon Game";
    unsigned int resolutionWidth = 1024;
    unsigned int resolutionHeight = 576; // 1024 * 9 / 16
    unsigned int frameRateLimit = 60;    // 0 = uncapped

    float tileSize = 128.f; // world pixels per tile

    // Seeds the game's Random. Fixed by default, so every run makes the same
    // random choices (as the unseeded C rand() did before S05). See D15.
    std::uint32_t seed = 1;

    BattleConfig battle;

    float visibleTilesX() const { return static_cast<float>(resolutionWidth) / tileSize; }
    float visibleTilesY() const { return static_cast<float>(resolutionHeight) / tileSize; }

    // World-space size of the gameplay camera: the visible tiles at 1 world
    // pixel per screen pixel, so the camera has the window's aspect ratio.
    float cameraViewWidth() const { return visibleTilesX() * tileSize; }
    float cameraViewHeight() const { return visibleTilesY() * tileSize; }
};
