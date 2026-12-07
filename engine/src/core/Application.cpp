#include "engine/core/Application.h"

#include "engine/render/SFMLRenderer.h"
#include "engine/logging/Logger.h"

namespace
{
    AssetDatabase LoadAssets(const EngineConfig &config, IGame &game)
    {
        AssetDatabase assets(config);
        game.RegisterAssets(assets);
        assets.finalize();
        return assets;
    }
}

Application::Application(IGame &game)
    : config_(game.Config()),
      assets_(LoadAssets(config_, game)),
      renderSystem_(std::make_unique<RenderSystem>(
          std::make_unique<SFMLRenderer>(config_),
          assets_.renderRepository(),
          config_.tileSheetPath,
          config_.tileSize))
{
    states_.Push(game.CreateInitialState(Services()));
}

EngineServices Application::Services()
{
    return EngineServices{input_, assets_, states_, clock_};
}

void Application::Update()
{
    states_.Update(static_cast<float>(clock_.DeltaTime()));
}

void Application::Render()
{
    states_.Render(*renderSystem_, static_cast<float>(clock_.DeltaTime()));
}

void Application::Run()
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

        Update();
        Render();

        clock_.EndFrame();
    }
    LOG_INFO("Engine shutting down.");
}
