#pragma once

#include <memory>
#include <string>
#include "engine/ecs/Registry.h"
#include "game/core/GameContext.h"
#include "game/events/GameEvents.h"
#include "engine/state/IGameState.h"


class InteractionManager;   // forward declaration — reference-only usage
// ---------------------------------------------------------------------------
// StateFactory — centralizes construction of pushable states so callers
// (GameplayState, InteractionManager, ...) depend on this interface instead
// of including every concrete state header directly.
// ---------------------------------------------------------------------------
namespace StateFactory
{
    std::unique_ptr<IGameState> MakeGameplay(GameContext ctx);
    std::unique_ptr<IGameState> MakePause(GameContext ctx);
    std::unique_ptr<IGameState> MakeInventory(GameContext ctx, Registry &registry, EntityID player);
    std::unique_ptr<IGameState> MakeDialogue(GameContext ctx, std::string text);
}