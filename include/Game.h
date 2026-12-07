#pragma once

#include <memory>
#include <string>
#include <SFML/System/Clock.hpp>

#include "engine/core/EngineConfig.h"
#include "engine/assets/AssetDatabase.h"
#include "engine/input/InputManager.h"
#include "engine/state/StateMachine.h"
#include "engine/state/IGameState.h"
#include "engine/render/RenderSystem.h"
#include "engine/events/EventQueue.h"
#include "engine/time/GameClock.h"
#include "engine/logging/Logger.h"
#include "game/events/GameEvents.h"
// ---------------------------------------------------------------------------
// Game — top-level owner of long-lived systems and the main loop.
//
// ---------------------------------------------------------------------------
class Game{
public:
    Game();

    void Run();

private:
    EngineConfig config_; // first: every engine subsystem below is built from it
    AssetDatabase assets_;
    InputManager input_;
    StateMachine<IGameState> states_;
    EventQueue<GameEvent> events_;
    std::unique_ptr<RenderSystem> renderSystem_;
    sf::Clock wallClock_;
    GameClock clock_;

    void Update(const GameClock& clock);
    void Render();
};