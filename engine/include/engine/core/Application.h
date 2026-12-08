#pragma once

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

// ---------------------------------------------------------------------------
// Application — owns the engine subsystems and runs the main loop.
//
// Construction: config from the game, AssetDatabase (engine sections, then
// game sections/files, then finalize), ResourceCache (on the database's
// resolver), RenderSystem (opens the window, loads the tile sheet through the
// cache), then the game's initial state.
//
// Run() returns the process exit code. On exit it drains the state stack
// (OnExit top to bottom), then calls IGame::OnShutdown. Members are destroyed
// in reverse order: the state stack and the renderer go before the assets and
// resources they read (queued text borrows its font until endFrame), and the
// game, declared first, goes last, so services the game owns outlive every
// state. If Run() exits by exception, states are destroyed without OnExit.
// ---------------------------------------------------------------------------
class Application
{
public:
    explicit Application(std::unique_ptr<IGame> game); // throws EngineException if null

    int Run();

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

    EngineServices Services();
    void Shutdown();
};
