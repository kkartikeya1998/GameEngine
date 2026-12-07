#pragma once

#include "engine/events/EventBus.h"
#include "engine/services/EngineServices.h"

struct GameConfig;
class Random;

// ---------------------------------------------------------------------------
// GameContext — what game states and game-side managers receive: the engine
// services plus RPG-only services. Holds EngineServices by value (it is just
// references), so a context built from a temporary never dangles. events,
// config and random are owned by PokemonGame, which outlives every state.
// ---------------------------------------------------------------------------
struct GameContext
{
    EngineServices engine;
    EventBus& events;
    const GameConfig& config;
    Random& random;
};
