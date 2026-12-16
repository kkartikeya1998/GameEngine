#pragma once

#include "engine/events/EventBus.h"
#include "engine/services/EngineServices.h"

namespace engine { class Random; }

namespace pokemon_rpg
{
struct ContentManifest;
struct GameConfig;
struct SessionContent;

// ---------------------------------------------------------------------------
// GameContext — what game states and game-side managers receive: the engine
// services plus RPG-only services. Holds EngineServices by value (it is just
// references), so a context built from a temporary never dangles. Everything
// else is owned by PokemonGame, which outlives every state.
// ---------------------------------------------------------------------------
struct GameContext
{
    engine::EngineServices engine;
    engine::EventBus& events;
    const GameConfig& config;
    engine::Random& random;
    const ContentManifest& content; // the start scene and the UI font
    const SessionContent& sessionContent; // prefabs and scenes, for the GameSession
};

} // namespace pokemon_rpg
