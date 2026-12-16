#pragma once

#include <memory>
#include <string>

#include "engine/input/KeyBindings.h"
#include "engine/state/IGameState.h"
#include "flappy/session/FlappySession.h"
#include "flappy/state/FlappyContext.h"
#include "flappy/state/FlappyInput.h"

namespace flappy
{
// ---------------------------------------------------------------------------
// Flappy's states, on the engine's StateMachine:
//
//   PlayState (bottom, owns the FlappySession)
//     + ReadyState     overlay until the first flap; pushed by PlayState::OnEnter
//     + PauseState     overlay on Escape
//     + GameOverState  overlay when the bird crashes; Space → restart + Ready
//
// Overlays keep the defaults: they freeze the state below (BlocksUpdateBelow)
// and let it render first (!BlocksRenderBelow), so the frozen world stays on
// screen behind them. Build states through FlappyStates::make*.
// ---------------------------------------------------------------------------

class PlayState : public engine::IGameState
{
public:
    explicit PlayState(FlappyContext ctx);

    void OnEnter() override;
    void Update(const engine::FrameTime &frameTime) override;
    void Render(engine::RenderSystem &renderSystem, const engine::FrameTime &frameTime) override;

    // Called by ReadyState: the round starts with a flap on the next update.
    void start();
    // Called by GameOverState: a fresh round, waiting for Ready again.
    void restart();

    const FlappySession &session() const { return session_; }

private:
    FlappyContext ctx_;
    FlappySession session_;
    engine::KeyBindings<FlappyIntent> input_;
    bool pendingFlap_ = false;
    bool overShown_ = false; // GameOverState pushed for this round
};

class ReadyState : public engine::IGameState
{
public:
    // play is below this overlay on the stack, so it outlives it (overlays
    // are popped, and destroyed on Clear, before the states under them).
    ReadyState(FlappyContext ctx, PlayState &play);

    void Update(const engine::FrameTime &frameTime) override;
    void Render(engine::RenderSystem &renderSystem, const engine::FrameTime &frameTime) override;

private:
    FlappyContext ctx_;
    PlayState &play_; // below this overlay (see the constructor)
    engine::KeyBindings<FlappyIntent> input_;
};

class PauseState : public engine::IGameState
{
public:
    explicit PauseState(FlappyContext ctx);

    void Update(const engine::FrameTime &frameTime) override;
    void Render(engine::RenderSystem &renderSystem, const engine::FrameTime &frameTime) override;

private:
    FlappyContext ctx_;
    engine::KeyBindings<FlappyIntent> input_;
};

class GameOverState : public engine::IGameState
{
public:
    // Input is ignored for this long, so a flap mashed at the crash doesn't
    // restart at once.
    static constexpr double kInputDelay = 0.4;

    // play is below this overlay on the stack (see ReadyState).
    GameOverState(FlappyContext ctx, PlayState &play);

    void Update(const engine::FrameTime &frameTime) override;
    void Render(engine::RenderSystem &renderSystem, const engine::FrameTime &frameTime) override;

private:
    FlappyContext ctx_;
    PlayState &play_; // below this overlay
    engine::KeyBindings<FlappyIntent> input_;
    double shownFor_ = 0.0;
};

namespace FlappyStates
{
    std::unique_ptr<engine::IGameState> makePlay(FlappyContext ctx);
    std::unique_ptr<engine::IGameState> makeReady(FlappyContext ctx, PlayState &play);
    std::unique_ptr<engine::IGameState> makePause(FlappyContext ctx);
    std::unique_ptr<engine::IGameState> makeGameOver(FlappyContext ctx, PlayState &play);
}

} // namespace flappy
