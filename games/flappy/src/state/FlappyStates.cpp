#include "flappy/state/FlappyStates.h"

#include <format>

#include "engine/logging/Logger.h"
#include "engine/render/RenderSystem.h"
#include "flappy/content/FlappyTuning.h"
#include "flappy/core/FlappyConfig.h"
#include "flappy/domain/ScoreService.h"

namespace flappy
{
using engine::CameraView;
using engine::Color;
using engine::FrameTime;
using engine::ICommand;
using engine::IGameState;
using engine::Key;
using engine::KeyBindings;
using engine::RenderLayer;
using engine::RenderSystem;
using engine::TriggerMode;
using engine::Vec2f;

namespace
{
    // ---- input -------------------------------------------------------------
    class FlapCommand : public ICommand<FlappyIntent>
    {
    public:
        void execute(FlappyIntent &intent) const override { intent.flap = true; }
    };

    class BackCommand : public ICommand<FlappyIntent>
    {
    public:
        void execute(FlappyIntent &intent) const override { intent.back = true; }
    };

    // ---- drawing -----------------------------------------------------------
    // The engine can't measure text, so centring uses an average glyph width
    // (a fraction of the character size). Close enough for short labels.
    constexpr float kGlyphWidth = 0.6f;

    void centredText(RenderSystem &rs, const FlappyContext &ctx, const std::string &text, float y,
                     unsigned int size, float z = 0.f)
    {
        const float width = static_cast<float>(text.size()) * static_cast<float>(size) * kGlyphWidth;
        const float x = (rs.viewportSize().x - width) * 0.5f;
        rs.submitText(RenderLayer::UI, z, ctx.font, text, x, y, size, ctx.tuning.text, true);
    }

    void dim(RenderSystem &rs, Color color)
    {
        const Vec2f viewport = rs.viewportSize();
        rs.submitRect(RenderLayer::ScreenOverlay, 0.f, 0.f, 0.f, viewport.x, viewport.y, color, true);
    }

    KeyBindings<FlappyIntent> defaultInput()
    {
        KeyBindings<FlappyIntent> bindings;
        FlappyInput::bindDefaults(bindings);
        return bindings;
    }
}

void FlappyInput::bindDefaults(KeyBindings<FlappyIntent> &bindings)
{
    auto flap = std::make_shared<FlapCommand>();
    bindings.bind(Key::Space, flap, TriggerMode::Press);
    bindings.bind(Key::Up, flap, TriggerMode::Press);
    bindings.bind(Key::W, flap, TriggerMode::Press);
    bindings.bind(Key::Escape, std::make_shared<BackCommand>(), TriggerMode::Press);
}

// ---- PlayState ---------------------------------------------------------------

PlayState::PlayState(FlappyContext ctx)
    : ctx_(ctx),
      session_(ctx.tuning, ctx.config.playfield, ctx.random, ctx.events, ctx.score),
      input_(defaultInput())
{
}

void PlayState::OnEnter()
{
    LOG_INFO("PlayState: OnEnter");
    ctx_.engine.states.Push(FlappyStates::makeReady(ctx_, *this));
}

void PlayState::Update(const FrameTime &frameTime)
{
    const FlappyIntent intent = input_.poll(ctx_.engine.input);
    if (intent.back)
    {
        ctx_.engine.states.Push(FlappyStates::makePause(ctx_));
        return;
    }

    session_.tick(frameTime, intent.flap || pendingFlap_);
    pendingFlap_ = false;

    if (session_.isOver() && !overShown_)
    {
        overShown_ = true;
        ctx_.engine.states.Push(FlappyStates::makeGameOver(ctx_, *this));
    }
}

void PlayState::Render(RenderSystem &renderSystem, const FrameTime &)
{
    // World space is the playfield; the view never moves.
    const Playfield &field = session_.playfield();
    renderSystem.SetCameraView(CameraView{field.width * 0.5f, field.height * 0.5f, field.width, field.height});
    session_.render(renderSystem);
    centredText(renderSystem, ctx_, std::to_string(ctx_.score.score()), 40.f, 56);
}

void PlayState::start()
{
    pendingFlap_ = true;
}

void PlayState::restart()
{
    session_.reset();
    pendingFlap_ = false;
    overShown_ = false;
}

// ---- ReadyState ----------------------------------------------------------------

ReadyState::ReadyState(FlappyContext ctx, PlayState &play) : ctx_(ctx), play_(play), input_(defaultInput())
{
}

void ReadyState::Update(const FrameTime &)
{
    const FlappyIntent intent = input_.poll(ctx_.engine.input);
    if (intent.back)
    {
        ctx_.engine.input.RequestQuit();
        return;
    }
    if (intent.flap)
    {
        ctx_.engine.states.Pop();
        play_.start();
    }
}

void ReadyState::Render(RenderSystem &rs, const FrameTime &)
{
    centredText(rs, ctx_, ctx_.config.windowTitle, 180.f, 64);
    centredText(rs, ctx_, "Space to flap", 420.f, 28);
    centredText(rs, ctx_, std::format("Best {}", ctx_.score.best()), 470.f, 24);
}

// ---- PauseState ----------------------------------------------------------------

PauseState::PauseState(FlappyContext ctx) : ctx_(ctx), input_(defaultInput())
{
}

void PauseState::Update(const FrameTime &)
{
    if (input_.poll(ctx_.engine.input).back)
        ctx_.engine.states.Pop();
}

void PauseState::Render(RenderSystem &rs, const FrameTime &)
{
    dim(rs, Color{0, 0, 0, 120});
    centredText(rs, ctx_, "Paused", 300.f, 56, 1.f);
    centredText(rs, ctx_, "Esc to resume", 380.f, 24, 1.f);
}

// ---- GameOverState -------------------------------------------------------------

GameOverState::GameOverState(FlappyContext ctx, PlayState &play) : ctx_(ctx), play_(play), input_(defaultInput())
{
}

void GameOverState::Update(const FrameTime &frameTime)
{
    shownFor_ += frameTime.dt;
    if (shownFor_ < kInputDelay)
        return;

    const FlappyIntent intent = input_.poll(ctx_.engine.input);
    if (intent.back)
    {
        ctx_.engine.input.RequestQuit();
        return;
    }
    if (intent.flap)
    {
        play_.restart();
        ctx_.engine.states.Replace(FlappyStates::makeReady(ctx_, play_));
    }
}

void GameOverState::Render(RenderSystem &rs, const FrameTime &)
{
    // The score is final here: BirdCrashed was dispatched at the end of the
    // frame that pushed this state, before its first Render.
    const ScoreService &score = ctx_.score;
    dim(rs, Color{0, 0, 0, 100});
    centredText(rs, ctx_, "Game over", 200.f, 56, 1.f);
    centredText(rs, ctx_, std::format("Score {}", score.score()), 300.f, 32, 1.f);
    centredText(rs, ctx_, score.newBest() ? std::format("New best {}", score.best())
                                          : std::format("Best {}", score.best()),
                350.f, 28, 1.f);
    if (shownFor_ >= kInputDelay)
        centredText(rs, ctx_, "Space to retry  Esc to quit", 460.f, 22, 1.f);
}

// ---- factory -------------------------------------------------------------------

namespace FlappyStates
{
    std::unique_ptr<IGameState> makePlay(FlappyContext ctx) { return std::make_unique<PlayState>(ctx); }
    std::unique_ptr<IGameState> makeReady(FlappyContext ctx, PlayState &play)
    {
        return std::make_unique<ReadyState>(ctx, play);
    }
    std::unique_ptr<IGameState> makePause(FlappyContext ctx) { return std::make_unique<PauseState>(ctx); }
    std::unique_ptr<IGameState> makeGameOver(FlappyContext ctx, PlayState &play)
    {
        return std::make_unique<GameOverState>(ctx, play);
    }
}

} // namespace flappy
