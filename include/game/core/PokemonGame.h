#pragma once

#include "engine/core/IGame.h"
#include "engine/events/EventQueue.h"
#include "game/core/GameConfig.h"
#include "game/core/Random.h"
#include "game/events/GameEvents.h"

// ---------------------------------------------------------------------------
// PokemonGame — the RPG's bootstrap for engine::Application.
//
// Supplies the engine config (derived from GameConfig), registers the game's
// asset sections/files and creates the first state. Owns the game-side
// services that states reference through GameContext (config, random, event
// queue), so it must outlive the Application (declare it first in main).
// ---------------------------------------------------------------------------
class PokemonGame final : public IGame
{
public:
    PokemonGame();

    EngineConfig Config() const override;
    void RegisterAssets(AssetDatabase &assets) override;
    std::unique_ptr<IGameState> CreateInitialState(EngineServices engine) override;

    const GameConfig &config() const { return config_; }

private:
    GameConfig config_;
    Random random_; // after config_: seeded from it
    EventQueue<GameEvent> events_;
};
