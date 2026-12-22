#include "pokemon_rpg/state/BattleState.h"

#include "engine/input/InputManager.h"
#include "engine/logging/Logger.h"
#include "pokemon_rpg/session/GameSession.h"
#include "pokemon_rpg/session/PlayerInput.h"
#include "pokemon_rpg/state/GameplayBindings.h"
#include "pokemon_rpg/state/MouseAim.h"
#include "pokemon_rpg/state/PlayerMenus.h"

namespace pokemon_rpg
{
using engine::AssetDatabase;
using engine::EventBus;
using engine::FontHandle;
using engine::FrameTime;
using engine::InputManager;
using engine::RenderSystem;

BattleState::BattleState(UiContext ui, const AssetDatabase &assets, EventBus &events, const GameConfig &config,
                         const GameSession &session, PlayerInput &player, InventoryService &inventory, FontHandle font)
    : ui_(ui),
      assets_(assets),
      session_(session),
      player_(player),
      inventory_(inventory),
      bindings_(GameplayBindings::makeBattle()),
      font_(font),
      hud_(assets, ui.input, config),
      sentOut_(events, assets)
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
    const InputManager &input = ui_.input;
    GameplayIntent intent = bindings_.poll(input);

    // An item would be used on the one that has fainted, and nothing revives yet (D218).
    if (session_.battles().isPlayerDown())
        intent.openInventory = false;

    // The player's id is asked for each time: a map change gives it a new one.
    openedMenu_ = PlayerMenus::open(intent, ui_, assets_, inventory_, session_.player());
    if (openedMenu_)
        return; // the world doesn't run this frame, so the line holds too

    if (intent.control.attack)
        intent.control.attack->aim = mouseAim(input, session_);
    if (intent.control.throwBall)
        intent.control.throwBall = mouseAim(input, session_);
    player_.steer(intent.control);
    sentOut_.update(static_cast<float>(frameTime.dt));
}

void BattleState::render(RenderSystem &renderSystem, const FrameTime &)
{
    hud_.render(renderSystem, session_, font_, sentOut_.shown());
}

} // namespace pokemon_rpg
