#include "game/core/PokemonGame.h"

#include "engine/state/IGameState.h"
#include "game/GameConstants.h"
#include "game/assets/AssetPaths.h"
#include "game/assets/GameAssets.h"
#include "game/core/GameContext.h"
#include "game/state/StateFactory.h"

EngineConfig PokemonGame::Config() const
{
    EngineConfig config;
    config.windowTitle = "Pokemon Game";
    config.windowWidth = GameConstants::GAME_RESOLUTION_W;
    config.windowHeight = GameConstants::GAME_RESOLUTION_H;
    config.frameRateLimit = GameConstants::FRAME_RATE;
    config.tileSize = static_cast<int>(GameConstants::TILE_SIZE);
    config.tileSheetPath = Assets::Objects::SIMPLE_SUMMER_TILES;
    return config;
}

void PokemonGame::RegisterAssets(AssetDatabase &assets)
{
    GameAssets::registerAndLoad(assets);
}

std::unique_ptr<IGameState> PokemonGame::CreateInitialState(EngineServices engine)
{
    return StateFactory::MakeGameplay(GameContext{engine, events_});
}
