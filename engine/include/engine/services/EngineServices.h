#pragma once

#include "engine/input/InputManager.h"
#include "engine/assets/AssetDatabase.h"
#include "engine/resources/ResourceCache.h"
#include "engine/state/StateMachine.h"
#include "engine/state/IGameState.h"
#include "engine/time/GameClock.h"

namespace engine
{
// ---------------------------------------------------------------------------
// EngineServices — non-owning bundle of references to the engine subsystems
// that states need. Cheap to copy; Application owns the subsystems and
// destroys the state stack before them, so they outlive every state's copy. Assets are read-only here: loading happens once at startup.
// Game-specific services (event bus, ...) are added by the game's own
// context type, so this stays non-templated.
// ---------------------------------------------------------------------------
struct EngineServices
{
    InputManager& input;
    const AssetDatabase& assets;
    StateMachine<IGameState>& states;
    const GameClock& clock;
    ResourceCache& resources; // textures and fonts, loaded once on first request
};

} // namespace engine
