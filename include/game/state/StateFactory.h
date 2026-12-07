#pragma once

#include <functional>
#include <memory>
#include <string>
#include "engine/ecs/Registry.h"
#include "game/core/GameContext.h"
#include "engine/state/IGameState.h"


class InventoryService;
// ---------------------------------------------------------------------------
// StateFactory — centralizes construction of pushable states so callers
// (GameplayState, StateStackPresenter, ...) depend on this interface instead
// of including every concrete state header directly.
// ---------------------------------------------------------------------------
namespace StateFactory
{
    std::unique_ptr<IGameState> MakeGameplay(GameContext ctx);
    std::unique_ptr<IGameState> MakePause(GameContext ctx);
    std::unique_ptr<IGameState> MakeInventory(GameContext ctx, InventoryService &inventory, EntityID player);
    std::unique_ptr<IGameState> MakeDialogue(GameContext ctx, std::string text, std::function<void()> onDone = {});
}