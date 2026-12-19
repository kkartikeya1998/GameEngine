#include "pokemon_rpg/state/BattleState.h"

#include "engine/input/InputManager.h"
#include "engine/logging/Logger.h"
#include "engine/render/CameraView.h"
#include "engine/state/StateMachine.h"
#include "pokemon_rpg/session/GameSession.h"
#include "pokemon_rpg/state/GameplayBindings.h"
#include "pokemon_rpg/state/StateFactory.h"

namespace pokemon_rpg
{
using engine::CameraView;
using engine::FontHandle;
using engine::FrameTime;
using engine::InputManager;
using engine::RenderSystem;
using engine::windowToWorld;

BattleState::BattleState(GameContext ctx, GameSession &session, FontHandle font)
    : ctx_(ctx),
      session_(session),
      bindings_(GameplayBindings::makeBattle()),
      font_(font),
      hud_(ctx.engine.assets, ctx.engine.input, ctx.config),
      sentOut_(ctx.events, ctx.engine.assets)
{
    LOG_INFO("Creating state");
}

void BattleState::onEnter()
{
    LOG_INFO("Entering state");
}

void BattleState::onExit()
{
    LOG_INFO("Exiting state");
}

void BattleState::update(const FrameTime &frameTime)
{
    LOG_TRACE("Updating state");
    const InputManager &input = ctx_.engine.input;
    GameplayIntent intent = bindings_.poll(input);

    openedMenu_ = intent.openPause || intent.openInventory;
    if (openedMenu_)
    {
        ctx_.engine.states.push(intent.openPause
                                    ? StateFactory::makePause(uiContextOf(ctx_))
                                    : StateFactory::makeInventory(uiContextOf(ctx_), ctx_.engine.assets,
                                                                  session_.inventory(), session_.player()));
        return; // the world doesn't run this frame, so the line holds too
    }

    // An attack press aims at the mouse in the world, through the camera view
    // the last frame was drawn with (B10).
    if (intent.control.attack)
        intent.control.attack->aim =
            windowToWorld(input.mousePosition(), input.windowSize(), session_.cameraView().value_or(CameraView{}));
    session_.steer(intent.control);
    sentOut_.update(static_cast<float>(frameTime.dt));
}

void BattleState::render(RenderSystem &renderSystem, const FrameTime &)
{
    hud_.render(renderSystem, session_, font_, sentOut_.shown());
}

} // namespace pokemon_rpg
