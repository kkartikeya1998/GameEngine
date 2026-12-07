#pragma once

#include <memory>
#include <string>
#include "game/core/GameContext.h"
#include "engine/input/KeyBindings.h"
#include "game/ecs/player/PlayerControlComponent.h"
#include "game/session/GameSession.h"
#include "game/events/GameplayEventHandler.h"
#include "game/ecs/interaction/InteractionManager.h"
#include "engine/state/IGameState.h"

class GameplayState : public IGameState
{
public:
    explicit GameplayState(
        GameContext ctx,
        std::filesystem::path fontPath = Assets::Fonts::PIXFAY);

    void OnEnter() override;
    void OnExit() override;
    void Update(const FrameTime &frameTime) override;
    void Render(RenderSystem &renderSystem, const FrameTime &frameTime) override;

private:
    GameContext ctx_;
    std::filesystem::path fontPath_;
    sf::Font font_;
    bool fontLoaded_ = false;

    KeyBindings<PlayerControlComponent> bindings_;
    // Created in OnEnter in this order and reset in reverse in OnExit:
    // interactions_ holds a grant function bound to session_'s InventoryService,
    // and eventHandler_ holds interactions_. interactions_ and eventHandler_
    // stay here (not in GameSession) until S14/S12: InteractionManager pushes
    // states, and the session may not depend on state/.
    std::unique_ptr<GameSession> session_;
    std::unique_ptr<InteractionManager> interactions_;
    std::unique_ptr<GameplayEventHandler> eventHandler_;
};