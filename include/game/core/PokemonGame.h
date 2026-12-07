#pragma once

#include "engine/core/IGame.h"
#include "engine/events/EventBus.h"
#include "game/core/GameConfig.h"
#include "game/core/Random.h"

// ---------------------------------------------------------------------------
// PokemonGame — the RPG's bootstrap for engine::Application.
//
// Supplies the engine config (derived from GameConfig), registers the game's
// asset sections/files and creates the first state. Owns the game-side
// services that states reference through GameContext (config, random, event
// bus). Application owns it and destroys it last, after every state.
// The bus is dispatched in OnFrameEnd, after every state has updated, so
// events are delivered each frame whichever state is on top (D5).
// ---------------------------------------------------------------------------
class PokemonGame final : public IGame
{
public:
    PokemonGame();

    EngineConfig Config() const override;
    void RegisterAssets(AssetDatabase &assets) override;
    std::unique_ptr<IGameState> CreateInitialState(EngineServices engine) override;
    void OnFrameEnd(const FrameTime &frameTime) override;

    const GameConfig &config() const { return config_; }
    EventBus &events() { return events_; }

private:
    GameConfig config_;
    Random random_; // after config_: seeded from it
    EventBus events_;
};
