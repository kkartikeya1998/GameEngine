#include "game/app/PokemonGame.h"

#include <format>

#include "engine/logging/Logger.h"
#include "engine/state/IGameState.h"
#include "game/content/AssetPaths.h"
#include "game/content/GameAssets.h"
#include "game/core/GameContext.h"
#include "game/state/StateFactory.h"

PokemonGame::PokemonGame()
    : random_(config_.seed)
{
    LOG_INFO(std::format("PokemonGame: random seed {}", config_.seed));
}

EngineConfig PokemonGame::Config() const
{
    EngineConfig config;
    config.windowTitle = config_.windowTitle;
    config.windowWidth = config_.resolutionWidth;
    config.windowHeight = config_.resolutionHeight;
    config.frameRateLimit = config_.frameRateLimit;
    config.tileSize = static_cast<int>(config_.tileSize);
    config.tileSheetPath = Assets::Objects::SIMPLE_SUMMER_TILES;
    return config;
}

void PokemonGame::RegisterAssets(AssetDatabase &assets)
{
    GameAssets::registerAndLoad(assets);
}

void PokemonGame::OnFrameEnd(const FrameTime &)
{
    events_.dispatch();
}

std::unique_ptr<IGameState> PokemonGame::CreateInitialState(EngineServices engine)
{
    return StateFactory::MakeGameplay(GameContext{engine, events_, config_, random_});
}
