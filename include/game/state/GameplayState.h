#pragma once

#include <filesystem>
#include <memory>

#include <SFML/Graphics/Font.hpp>

#include "engine/input/KeyBindings.h"
#include "engine/state/IGameState.h"
#include "game/core/GameContext.h"
#include "game/ecs/player/PlayerControlComponent.h"
#include "game/state/StateStackPresenter.h"

class GameSession;

class GameplayState : public IGameState
{
public:
    // Uses the game font (Assets::Fonts::PIXFAY).
    explicit GameplayState(GameContext ctx);
    // An empty fontPath means no font: text is not drawn.
    GameplayState(GameContext ctx, std::filesystem::path fontPath);
    ~GameplayState() override; // out of line: GameSession is incomplete here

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