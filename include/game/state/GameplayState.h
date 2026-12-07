#pragma once

#include <memory>
#include <string>
#include "game/assets/AssetPaths.h"
#include "game/core/GameContext.h"
#include "engine/input/KeyBindings.h"
#include "game/ecs/player/PlayerControlComponent.h"
#include "game/session/GameSession.h"
#include "game/state/StateStackPresenter.h"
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
    // Before session_: the session's InteractionDirector holds a reference to it.
    StateStackPresenter presenter_;
    // Created in OnEnter, reset in OnExit.
    std::unique_ptr<GameSession> session_;
};