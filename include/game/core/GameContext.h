#pragma once

#include "engine/events/EventQueue.h"
#include "engine/services/EngineServices.h"
#include "game/events/GameEvents.h"

// ---------------------------------------------------------------------------
// GameContext — what game states and game-side managers receive: the engine
// services plus RPG-only services. Holds EngineServices by value (it is just
// references), so a context built from a temporary never dangles.
// ---------------------------------------------------------------------------
struct GameContext
{
    EngineServices engine;
    EventQueue<GameEvent>& events;
};
