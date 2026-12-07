#pragma once

#include "engine/core/IGame.h"
#include "engine/events/EventQueue.h"
#include "game/events/GameEvents.h"

// ---------------------------------------------------------------------------
// PokemonGame — the RPG's bootstrap for engine::Application.
//
// Supplies the engine config, registers the game's asset sections/files and
// creates the first state. Owns the game-side services that states reference
// through GameContext (the event queue), so it must outlive the Application
// (declare it first in main).
// ---------------------------------------------------------------------------
class PokemonGame final : public IGame
{
public:
    EngineConfig Config() const override;
    void RegisterAssets(AssetDatabase &assets) override;
    std::unique_ptr<IGameState> CreateInitialState(EngineServices engine) override;

private:
    EventQueue<GameEvent> events_;
};
