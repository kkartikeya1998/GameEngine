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
#include "engine/services/EngineServices.h"
#include "engine/time/GameClock.h"

// ---------------------------------------------------------------------------
// Application — owns the engine subsystems and runs the main loop.
//
// Construction: config from the game, AssetDatabase (engine sections, then
// game sections/files, then finalize), RenderSystem (opens the window), then
// the game's initial state. Members are destroyed in reverse order, so the
// state stack goes before the assets it reads.
//
// `game` is only used during construction, but it must outlive the Application:
// the states it creates may reference services the game owns.
// ---------------------------------------------------------------------------
class Application
{
public:
    explicit Application(IGame &game);

    void Run();

private:
    EngineConfig config_; // every engine subsystem below is built from it
    AssetDatabase assets_;
    InputManager input_;
    StateMachine<IGameState> states_;
    std::unique_ptr<RenderSystem> renderSystem_;
    sf::Clock wallClock_;
    GameClock clock_; // built from config_ (declared above)

    EngineServices Services();
    void Update(const FrameTime &frameTime);
    void Render(const FrameTime &frameTime);
};
