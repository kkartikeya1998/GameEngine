#include "pokemon_rpg/state/ExplorationState.h"

#include <utility>

#include "engine/logging/Logger.h"
#include "engine/state/StateMachine.h"
#include "pokemon_rpg/session/GameSession.h"
#include "pokemon_rpg/session/PlayerInput.h"
#include "pokemon_rpg/state/GameplayBindings.h"
#include "pokemon_rpg/state/MouseAim.h"
#include "pokemon_rpg/state/PlayerMenus.h"

namespace pokemon_rpg
{
using engine::AssetDatabase;
using engine::FrameTime;

ExplorationState::ExplorationState(UiContext ui, const AssetDatabase &assets, const GameSession &session,
                                   PlayerInput &player, InventoryService &inventory, MakeTeamFn makeTeam)
    : ui_(ui),
      assets_(assets),
      session_(session),
      player_(player),
      inventory_(inventory),
      makeTeam_(std::move(makeTeam)),
      bindings_(GameplayBindings::makeExploration())
{
    LOG_INFO("Creating state");
}

void ExplorationState::onEnter()
{
    LOG_INFO("Entering state");
}

void ExplorationState::onExit()
{
    LOG_INFO("Exiting state");
}

bool ExplorationState::openMenu(const GameplayIntent &intent)
{
    // The player's id is asked for each time: a map change gives it a new one.
    if (PlayerMenus::open(intent, ui_, assets_, inventory_, session_.player()))
        return true;
    // This state is still there for a frame after a battle began, which has no team screen.
    if (!intent.openTeam || session_.battles().isRunning())
        return false;
    ui_.states.push(makeTeam_());
    return true;
}

void ExplorationState::update(const FrameTime &)
{
    LOG_TRACE("Updating state");
    GameplayIntent intent = bindings_.poll(ui_.input);

    openedMenu_ = openMenu(intent);
    if (openedMenu_)
        return;
    if (intent.control.throwBall)
        intent.control.throwBall = mouseAim(ui_.input, session_);
    player_.steer(intent.control);
}

} // namespace pokemon_rpg
