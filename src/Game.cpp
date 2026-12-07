#include "Game.h"
#include "engine/render/SFMLRenderer.h"
#include "game/state/GameplayState.h"
#include "game/GameConstants.h"
#include "game/ecs/inventory/InventorySystem.h"
#include "game/assets/AssetPaths.h"
#include "game/assets/GameAssets.h"
#include "game/state/StateFactory.h"
#include "game/core/GameContext.h"

namespace
{
    EngineConfig MakeEngineConfig()
    {
        EngineConfig config;
        config.windowTitle = "Pokemon Game";
        config.windowWidth = GameConstants::GAME_RESOLUTION_W;
        config.windowHeight = GameConstants::GAME_RESOLUTION_H;
        config.frameRateLimit = GameConstants::FRAME_RATE;
        config.tileSize = static_cast<int>(GameConstants::TILE_SIZE);
        return config;
    }

    AssetDatabase LoadAssets(const EngineConfig &config)
    {
        AssetDatabase assets(config);
        GameAssets::registerAndLoad(assets);
        return assets;
    }
}

Game::Game()
    : config_(MakeEngineConfig()),
      assets_(LoadAssets(config_)),
      renderSystem_(std::make_unique<RenderSystem>(
          std::make_unique<SFMLRenderer>(config_),
          assets_.renderRepository(),
          Assets::Objects::SIMPLE_SUMMER_TILES,
          config_.tileSize))
{
    states_.Push(StateFactory::MakeGameplay(
        GameContext{EngineServices{input_, assets_, states_, clock_}, events_}));
}

void Game::Update(const GameClock &clock)
{
    states_.Update(static_cast<float>(clock.DeltaTime()));
}

void Game::Render()
{
    states_.Render(*renderSystem_, static_cast<float>(clock_.DeltaTime()));
}

void Game::Run()
{
    LOG_INFO("Engine startup complete. Entering main loop.");
    while (renderSystem_->isOpen())
    {
        clock_.BeginFrame(wallClock_.restart().asSeconds());
        Logger::SetFrameNumber(clock_.FrameNumber());

        while (auto event = renderSystem_->pollEvent())
        {
            input_.ProcessEvent(*event);
        }

        if (input_.ShouldQuit())
        {
            break;
        }

        input_.PollEvents();

        Update(clock_);
        Render();

        clock_.EndFrame();
    }
    LOG_INFO("Engine shutting down.");
}