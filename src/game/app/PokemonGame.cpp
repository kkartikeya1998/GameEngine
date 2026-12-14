#include "game/app/PokemonGame.h"

#include <format>

#include "engine/assets/FileSystemAssetResolver.h"
#include "engine/ecs/EngineComponents.h"
#include "engine/logging/Logger.h"
#include "engine/state/IGameState.h"
#include "game/content/ContentManifestLoader.h"
#include "game/content/GameAssets.h"
#include "game/core/GameContext.h"
#include "game/ecs/GameComponents.h"
#include "game/session/MapLinks.h"
#include "game/state/StateFactory.h"

PokemonGame::PokemonGame(std::filesystem::path assetRoot)
    : assetRoot_(std::move(assetRoot)),
      content_(ContentManifestLoader::load(FileSystemAssetResolver(assetRoot_))),
      random_(config_.seed)
{
    registerEngineComponents(components_);
    registerGameComponents(components_, random_);
    LOG_INFO(std::format("PokemonGame: asset root {}, random seed {}", assetRoot_.generic_string(), config_.seed));
}

EngineConfig PokemonGame::Config() const
{
    EngineConfig config;
    config.windowTitle = config_.windowTitle;
    config.windowWidth = config_.resolutionWidth;
    config.windowHeight = config_.resolutionHeight;
    config.frameRateLimit = config_.frameRateLimit;
    config.tileSize = static_cast<int>(config_.tileSize);
    config.assetRoot = assetRoot_;
    return config;
}

void PokemonGame::RegisterAssets(AssetDatabase &assets)
{
    GameAssets::registerAndLoad(assets, content_, assetRoot_);
}

void PokemonGame::OnFrameEnd(const FrameTime &)
{
    events_.dispatch();
}

std::unique_ptr<IGameState> PokemonGame::CreateInitialState(EngineServices engine)
{
    // The first hook with a finalized database: link the listed maps against
    // it, so a bad map reference fails startup like any content error.
    MapLinks::checkAll(content_.maps, engine.assets);
    return StateFactory::MakeGameplay(GameContext{engine, events_, config_, random_, content_});
}
