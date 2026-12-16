#include <format>
#include <iterator>
#include <string>
#include <utility>

#include "engine/input/InputManager.h"

#include "pokemon_rpg/state/GameplayState.h"
#include "pokemon_rpg/core/ContentManifest.h"
#include "pokemon_rpg/session/GameSession.h"
#include "pokemon_rpg/events/BattleEvents.h"
#include "pokemon_rpg/events/ProgressionEvents.h"
#include "pokemon_rpg/state/DamagePopup.h"
#include "pokemon_rpg/state/GameplayBindings.h"
#include "pokemon_rpg/state/StateFactory.h"

#include "engine/logging/Logger.h"
#include "pokemon_rpg/core/GameConfig.h"

namespace pokemon_rpg
{
using engine::Color;
using engine::FrameTime;
using engine::InputManager;
using engine::RenderSystem;
using engine::windowToWorld;

namespace
{
#ifdef ENGINE_DEBUG
    // The F5 binding cycles these scenes to exercise GameSession::requestMapChange.
    constexpr const char *kDebugSceneCycle[] = {"route_1", "viridian_forest"};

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
      bindings_(GameplayBindings::makeDefault()),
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

    // Damage numbers: a fact from the session's battle, shown by presentation.
    subs_.add(ctx_.events.subscribe<CombatantDamaged>([this](const CombatantDamaged &hit)
    {
        if (!session_)
            return;
        DamagePopup::Text popup = DamagePopup::of(hit.amount, hit.effectiveness);
        session_->popUp(hit.target, hit.position, std::move(popup.text), popup.color);
    }));

    // Exp and level ups (E05): the level line sits above the exp line.
    subs_.add(ctx_.events.subscribe<ExperienceGained>([this](const ExperienceGained &gained)
    {
        if (session_)
            session_->popUp(gained.entity, gained.position, std::format("+{} Exp", gained.amount),
                            Color{120, 200, 255, 255});
    }));
    subs_.add(ctx_.events.subscribe<LeveledUp>([this](const LeveledUp &up)
    {
        if (session_)
            session_->popUp(up.entity, {up.position.x, up.position.y - ctx_.config.tileSize * 0.25f},
                            std::format("Lv. {}!", up.level), Color{255, 215, 64, 255});
    }));

    // The cache owns the font (loaded once per process); popups submit its handle.
    if (!fontPath_.empty())
        font_ = ctx_.engine.resources.font(fontPath_.generic_string());
}

void GameplayState::onExit()
{
    LOG_INFO("Exiting state");
    subs_.clear();
    session_.reset();
}

void GameplayState::update(const FrameTime &frameTime)
{
    LOG_TRACE("Updating State");
    if (!session_)
        return;

    GameplayIntent intent = bindings_.poll(ctx_.engine.input);
    // The mouse in the world, through the last frame's camera view (B10).
    const InputManager &input = ctx_.engine.input;
    intent.control.aim = windowToWorld(input.mousePosition(), input.windowSize(), lastView_);
    if (intent.openPause)
    {
        ctx_.engine.states.push(StateFactory::makePause(ctx_));
        return;
    }
    if (intent.openInventory)
    {
        ctx_.engine.states.push(StateFactory::makeInventory(ctx_, session_->inventory(), session_->player()));
        return;
    }

#ifdef ENGINE_DEBUG
    if (intent.cycleDebugMap)
        session_->requestMapChange(nextDebugScene(session_->sceneId())); // applied at the end of this tick
    if (intent.debugLevelUp)
    {
        ProgressionService &progression = session_->progression();
        (void)progression.grant(session_->player(), progression.toNextLevel(session_->player())); // 0 at level 100
    }
#endif

    session_->tick(frameTime, intent.control);
}

void GameplayState::render(RenderSystem &renderSystem, const FrameTime &)
{
    if (!session_)
        return;

    lastView_ = renderer_.render(renderSystem, *session_, font_); // for the next update's aim
}

} // namespace pokemon_rpg
