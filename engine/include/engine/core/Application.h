#pragma once

#include <functional>
#include <memory>
#include <SFML/System/Clock.hpp>

#include "engine/core/EngineConfig.h"
#include "engine/core/IGame.h"
#include "engine/assets/AssetDatabase.h"
#include "engine/input/InputManager.h"
#include "engine/state/StateMachine.h"
#include "engine/state/IGameState.h"
#include "engine/render/RenderSystem.h"
#include "engine/resources/ResourceCache.h"
#include "engine/services/EngineServices.h"
#include "engine/time/GameClock.h"

namespace engine
{
/// Makes the backend that RenderSystem draws to and Application pumps window
/// events from: called once, in Application's constructor, after the
/// ResourceCache exists. The backend may hold `resources`: the cache outlives it,
/// because the RenderSystem that owns the backend is destroyed first. Must not return null.
using RendererFactory = std::function<std::unique_ptr<IRenderer>(const EngineConfig &config, ResourceCache &resources)>;

/// The window backend: an SFMLRenderer, which opens the window `config` describes.
/// Application's default.
std::unique_ptr<IRenderer> makeSfmlRenderer(const EngineConfig &config, ResourceCache &resources);

// ---------------------------------------------------------------------------
// Application — owns the engine subsystems and runs the main loop.
//
// Construction: config from the game, AssetDatabase (engine sections, then
// game sections/files, then finalize), ResourceCache (on the database's
// resolver), RenderSystem (on the backend the RendererFactory makes: by
// default makeSfmlRenderer, which opens the window), then the game's initial
// state.
//
// run() loops while the backend is open: each frame pumps its window events,
// updates the states, calls IGame::onFrameEnd and renders. A headless backend
// (tests) ends the loop by reporting itself closed.
//
// run() returns the process exit code. On exit it drains the state stack
// (onExit top to bottom), then calls IGame::onShutdown. Members are destroyed
// in reverse order: the state stack and the renderer go before the assets and
// resources they read (queued text borrows its font until endFrame), and the
// game, declared first, goes last, so services the game owns outlive every
// state. If run() exits by exception, states are destroyed without onExit.
// ---------------------------------------------------------------------------
class Application
{
public:
    /// Throws EngineException if `game` is null or `makeRenderer` returns null.
    explicit Application(std::unique_ptr<IGame> game, RendererFactory makeRenderer = makeSfmlRenderer);

    /// Runs frames until the backend reports itself closed or the input asks to quit
    /// (a Closed event, InputManager::requestQuit), then drains the state stack and
    /// calls IGame::onShutdown. Returns the process exit code, 0.
    int run();

private:
    std::unique_ptr<IGame> game_; // first member: outlives every subsystem and state below
    EngineConfig config_; // every engine subsystem below is built from it
    AssetDatabase assets_;
    ResourceCache resources_; // after assets_ (uses its resolver), before everything holding its handles
    InputManager input_;
    StateMachine<IGameState> states_;
    // The backend inside renderSystem_, which owns it (same lifetime as this
    // object). Only Application pumps its window events; states can't.
    IRenderer *window_ = nullptr;
    std::unique_ptr<RenderSystem> renderSystem_;
    sf::Clock wallClock_;
    GameClock clock_; // built from config_ (declared above)

    EngineServices services();
    void shutdown();
};

} // namespace engine
