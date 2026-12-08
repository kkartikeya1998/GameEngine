#include "engine/core/Application.h"

#include "render/SFMLRenderer.h"

#include <SFML/System/Time.hpp>
#include "engine/logging/Logger.h"
#include "engine/utility/EngineExceptions.h"

namespace
{
    IGame &RequireGame(const std::unique_ptr<IGame> &game)
    {
        if (!game)
            throw EngineException("Application: no game supplied");
        return *game;
    }

    AssetDatabase LoadAssets(const EngineConfig &config, IGame &game)
    {
        AssetDatabase assets(config);
        game.RegisterAssets(assets);
        assets.finalize();
        return assets;
    }
}

Application::Application(std::unique_ptr<IGame> game)
    : game_(std::move(game)),
      config_(RequireGame(game_).Config()),
      assets_(LoadAssets(config_, *game_)),
      resources_(assets_.resolver()),
      renderSystem_(std::make_unique<RenderSystem>(
          std::make_unique<SFMLRenderer>(config_, resources_),
          resources_,
          assets_.renderRepository(),
          config_.tileSheetPath,
          config_.tileSize)),
      clock_(config_.fixedHz, config_.maxFixedSteps)
{
    states_.Push(game_->CreateInitialState(Services()));
}

EngineServices Application::Services()
{
    return EngineServices{input_, assets_, states_, clock_, resources_};
}

void Application::Shutdown()
{
    LOG_INFO("Engine shutting down.");
    states_.Clear();
    game_->OnShutdown();
}

int Application::Run()
{
    LOG_INFO("Engine startup complete. Entering main loop.");
    while (renderSystem_->isOpen())
    {
        const FrameTime &frameTime = clock_.BeginFrame(wallClock_.restart().asSeconds());
        Logger::SetFrameNumber(frameTime.frame);

        while (auto event = renderSystem_->pollEvent())
        {
            input_.ProcessEvent(*event);
        }

        if (input_.ShouldQuit())
        {
            break;
        }

        input_.PollEvents();

        states_.Update(frameTime);
        game_->OnFrameEnd(frameTime);
        states_.Render(*renderSystem_, frameTime);
    }
    Shutdown();
    return 0;
}
