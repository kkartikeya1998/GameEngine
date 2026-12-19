#include <iterator>
#include <string>
#include <string_view>
#include <utility>

#include "engine/input/InputManager.h"
#include "engine/render/CameraView.h"

#include "pokemon_rpg/state/GameplayState.h"
#include "pokemon_rpg/core/ContentManifest.h"
#include "pokemon_rpg/session/GameSession.h"
#include "pokemon_rpg/state/GameplayBindings.h"
#include "pokemon_rpg/state/StateFactory.h"

#include "engine/logging/Logger.h"

namespace pokemon_rpg
{
using engine::CameraView;
using engine::FrameTime;
using engine::InputManager;
using engine::RenderSystem;
using engine::windowToWorld;

namespace
{
#ifdef ENGINE_DEBUG
    // The F5 binding cycles these scenes to exercise GameSession::requestMapChange.
    constexpr const char *kDebugSceneCycle[] = {"route_1", "viridian_forest"};

    // F8 puts these in the player's slots 1-4.
    constexpr std::string_view kDebugMoves[] = {"ember", "whirlpool", "lava_plume", "flamethrower"};

    std::string nextDebugScene(const std::string &current)
    {
        const std::size_t count = std::size(kDebugSceneCycle);
        for (std::size_t i = 0; i < count; ++i)
            if (kDebugSceneCycle[i] == current)
                return kDebugSceneCycle[(i + 1) % count];
        return kDebugSceneCycle[0];
    }
#endif
}

GameplayState::GameplayState(GameContext ctx)
    : GameplayState(ctx, ctx.content.uiFont)
{
}

GameplayState::~GameplayState() = default;

GameplayState::GameplayState(GameContext ctx,
                             std::filesystem::path fontPath)
    : ctx_(ctx),
      fontPath_(std::move(fontPath)),
      exploration_(GameplayBindings::makeExploration()),
      battle_(GameplayBindings::makeBattle()),
      debug_(GameplayBindings::makeDebug()),
      renderer_(ctx.engine.resources, ctx.engine.assets, ctx.engine.input, ctx.config),
      presenter_(ctx)
{
    LOG_INFO("Creating state");
}

void GameplayState::onEnter()
{
    LOG_INFO("Entering State");
    // The session starts on entering gameplay, not at app boot. Its constructor
    // enters the scene and spawns the player and camera.
    session_ = std::make_unique<GameSession>(
        SessionDeps{ctx_.engine.assets, ctx_.events, ctx_.config, ctx_.random, presenter_, presenter_,
                    ctx_.sessionContent},
        ctx_.content.startScene);

    // Damage numbers and exp: facts shown as popups over the session.
    popups_.emplace(ctx_.events, *session_);
    // The level up of the player: a notice beside the HUD's exp bar.
    levelUp_.emplace(ctx_.events, *session_);
    // The next Pokemon of a led team: a line at the top.
    sentOut_.emplace(ctx_.events, ctx_.engine.assets);

    // The cache owns the font (loaded once per process); popups submit its handle.
    if (!fontPath_.empty())
        font_ = ctx_.engine.resources.font(fontPath_.generic_string());
}

void GameplayState::onExit()
{
    LOG_INFO("Exiting state");
    sentOut_.reset();
    levelUp_.reset(); // before the session they hold
    popups_.reset();
    session_.reset();
}

void GameplayState::update(const FrameTime &frameTime)
{
    LOG_TRACE("Updating State");
    if (!session_)
        return;
    menuOpen_ = false; // on top again

    GameplayIntent intent = exploration_.poll(ctx_.engine.input);
    // Only the attacks: the rest is in both maps and would count twice.
    intent.control.attack = battle_.poll(ctx_.engine.input).control.attack;
    // An attack press aims at the mouse in the world, through the camera view
    // the last frame was drawn with (B10).
    if (intent.control.attack)
    {
        const InputManager &input = ctx_.engine.input;
        intent.control.attack->aim = windowToWorld(input.mousePosition(), input.windowSize(),
                                                    session_->cameraView().value_or(CameraView{}));
    }
    if (intent.openPause)
    {
        menuOpen_ = true;
        ctx_.engine.states.push(StateFactory::makePause(ctx_));
        return;
    }
    if (intent.openInventory)
    {
        menuOpen_ = true;
        ctx_.engine.states.push(StateFactory::makeInventory(ctx_, session_->inventory(), session_->player()));
        return;
    }

#ifdef ENGINE_DEBUG
    const GameplayIntent debug = debug_.poll(ctx_.engine.input);
    if (debug.cycleDebugMap)
        session_->requestMapChange(nextDebugScene(session_->sceneId())); // applied at the end of this tick
    if (debug.debugLevelUp)
    {
        ProgressionService &progression = session_->progression();
        (void)progression.grant(session_->player(), progression.toNextLevel(session_->player())); // 0 at level 100
    }
    if (debug.debugTeachMoves)
        session_->teachPlayer(kDebugMoves);
#endif

    levelUp_->update(static_cast<float>(frameTime.dt));
    sentOut_->update(static_cast<float>(frameTime.dt));
    session_->steer(intent.control);
    session_->tick(frameTime);
}

void GameplayState::updateBlocked(const FrameTime &frameTime)
{
    if (session_ && !menuOpen_)
        session_->playOutEffects(static_cast<float>(frameTime.dt));
}

void GameplayState::render(RenderSystem &renderSystem, const FrameTime &)
{
    if (!session_)
        return;

    const auto levelUp = levelUp_ ? levelUp_->shown() : std::nullopt;
    const auto sentOut = sentOut_ ? sentOut_->shown() : std::nullopt;
    renderer_.render(renderSystem, *session_, font_, levelUp, sentOut);
}

} // namespace pokemon_rpg
