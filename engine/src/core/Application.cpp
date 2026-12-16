#include "engine/core/Application.h"

#include "render/SFMLRenderer.h"

#include <SFML/System/Time.hpp>
#include "engine/logging/Logger.h"
#include "engine/utility/EngineExceptions.h"

namespace engine
{
namespace
{
    IGame &requireGame(const std::unique_ptr<IGame> &game)
    {
        if (!game)
            throw EngineException("Application: no game supplied");
        return *game;
    }

    AssetDatabase loadAssets(const EngineConfig &config, IGame &game)
    {
        AssetDatabase assets(config);
        game.registerAssets(assets);
        assets.finalize();
        return assets;
    }

    // Opens the window. window is set to the backend, which the returned
    // RenderSystem owns.
    std::unique_ptr<RenderSystem> makeRenderSystem(const EngineConfig &config, ResourceCache &resources,
                                                   IRenderer *&window)
    {
        auto backend = std::make_unique<SFMLRenderer>(config, resources);
        window = backend.get();
        return std::make_unique<RenderSystem>(std::move(backend), resources, config.tileSize);
    }
}

Application::Application(std::unique_ptr<IGame> game)
    : game_(std::move(game)),
      config_(requireGame(game_).config()),
      assets_(loadAssets(config_, *game_)),
      resources_(assets_.resolver()),
      renderSystem_(makeRenderSystem(config_, resources_, window_)),
      clock_(config_.fixedHz, config_.maxFixedSteps)
{
    // The size the backend created the window with; Resized events update it.
    input_.setWindowSize(Vec2u{config_.windowWidth, config_.windowHeight});
    states_.push(game_->createInitialState(services()));
}

EngineServices Application::services()
{
    return EngineServices{input_, assets_, states_, clock_, resources_};
}

void Application::shutdown()
{
    LOG_INFO("Engine shutting down.");
    states_.clear();
    game_->onShutdown();
}

int Application::run()
{
    LOG_INFO("Engine startup complete. Entering main loop.");
    while (renderSystem_->isOpen())
    {
        const FrameTime &frameTime = clock_.beginFrame(wallClock_.restart().asSeconds());
        Logger::setFrameNumber(frameTime.frame);

        // Pump the window's events into Input (D35): this frame's presses,
        // releases and focus changes, before any state reads them.
        input_.beginFrame();
        while (const std::optional<WindowEvent> event = window_->pollEvent())
        {
            input_.handleEvent(*event);
        }

        if (input_.shouldQuit())
        {
            break;
        }

        states_.update(frameTime);
        game_->onFrameEnd(frameTime);
        states_.render(*renderSystem_, frameTime);
    }
    shutdown();
    return 0;
}

} // namespace engine
