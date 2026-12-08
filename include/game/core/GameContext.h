#pragma once

#include "engine/events/EventBus.h"
#include "engine/services/EngineServices.h"

struct ContentManifest;
struct GameConfig;
class Random;

// ---------------------------------------------------------------------------
// GameContext — what game states and game-side managers receive: the engine
// services plus RPG-only services. Holds EngineServices by value (it is just
// references), so a context built from a temporary never dangles. events,
// config, random and content are owned by PokemonGame, which outlives every
// state.
// ---------------------------------------------------------------------------
struct GameContext
{
    EngineServices engine;
    EventBus& events;
    const GameConfig& config;
    Random& random;
    const ContentManifest& content; // maps and the UI font
};
