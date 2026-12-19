#include <iterator>
#include <string>
#include <string_view>
#include <utility>

#include "engine/state/StateMachine.h"

#include "pokemon_rpg/state/GameplayState.h"
#include "pokemon_rpg/core/ContentManifest.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/events/BattleEvents.h"
#include "pokemon_rpg/session/GameSession.h"
#include "pokemon_rpg/state/GameplayBindings.h"
#include "pokemon_rpg/state/StateFactory.h"

#include "engine/logging/Logger.h"

namespace pokemon_rpg
{
using engine::FrameTime;
using engine::RenderSystem;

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
      debug_(GameplayBindings::makeDebug()),
      renderer_(ctx.engine.resources, ctx.engine.assets, ctx.config),
      shake_(ctx.config.cameraShake),
      presenter_(uiContextOf(ctx), ctx.config.evolution)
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

    // Damage numbers, exp and items got: facts shown as popups over the session.
    popups_.emplace(ctx_.events, *session_, ctx_.engine.assets, ctx_.config.battle.healthBar);
    // The level up of the player: a notice beside the HUD's exp bar.
    levelUp_.emplace(ctx_.events, *session_);
    // A blow to the player shakes the picture, by the share of health it took (D191).
    subs_.add(ctx_.events.subscribe<CombatantDamaged>([this](const CombatantDamaged &hit)
    {
        if (hit.target == session_->player() && hit.hpMax > 0)
            shake_.hit(static_cast<float>(hit.hpLost) / static_cast<float>(hit.hpMax));
    }));

    // The cache owns the font (loaded once per process); popups submit its handle.
    if (!fontPath_.empty())
        font_ = ctx_.engine.resources.font(fontPath_.generic_string());
}

void GameplayState::onExit()
{
    LOG_INFO("Exiting state");
    battle_ = nullptr; // it was above this one, so it is gone already
    subs_.clear();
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

    const bool steered = battle_ != nullptr; // by BattleState, which is above and so was updated first
    // A battle that began since the last tick (E, a dialogue's end), or ended
    // since (a map change). Before a menu is pushed, so that it lands on top.
    followBattle();
    if (!steered)
    {
        const GameplayIntent intent = exploration_.poll(ctx_.engine.input);
        if (intent.openPause)
        {
            menuOpen_ = true;
            ctx_.engine.states.push(StateFactory::makePause(uiContextOf(ctx_)));
            return;
        }
        if (intent.openInventory)
        {
            menuOpen_ = true;
            ctx_.engine.states.push(StateFactory::makeInventory(uiContextOf(ctx_), ctx_.engine.assets,
                                                                      session_->inventory(), session_->player()));
            return;
        }
        session_->steer(intent.control);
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
    shake_.update(static_cast<float>(frameTime.dt));
    session_->tick(frameTime);
    followBattle(); // one that the tick began or ended
}

void GameplayState::followBattle()
{
    const bool running = session_->battles().isRunning();
    if (running && !battle_)
    {
        auto battle = StateFactory::makeBattle(ctx_, *session_, font_);
        battle_ = battle.get();
        ctx_.engine.states.push(std::move(battle));
    }
    else if (!running && battle_)
    {
        // Not pop: the tick that ended the battle may have pushed a dialogue.
        ctx_.engine.states.remove(battle_);
        battle_ = nullptr;
    }
}

void GameplayState::updateBlocked(const FrameTime &frameTime)
{
    shake_.update(static_cast<float>(frameTime.dt));
    if (session_ && !menuOpen_)
        session_->playOutEffects(static_cast<float>(frameTime.dt));
}

void GameplayState::render(RenderSystem &renderSystem, const FrameTime &)
{
    if (!session_)
        return;

    const auto levelUp = levelUp_ ? levelUp_->shown() : std::nullopt;
    renderer_.render(renderSystem, *session_, font_, levelUp, shake_.offset());
}

} // namespace pokemon_rpg
