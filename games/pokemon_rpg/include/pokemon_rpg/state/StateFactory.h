#pragma once

#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include "engine/ecs/EntityID.h"
#include "pokemon_rpg/core/GameContext.h"
#include "engine/state/IGameState.h"

namespace pokemon_rpg
{

class EvolutionService;
class InventoryService;
struct EvolutionView;
// ---------------------------------------------------------------------------
// StateFactory — centralizes construction of pushable states so callers
// (GameplayState, StateStackPresenter, ...) depend on this interface instead
// of including every concrete state header directly.
// ---------------------------------------------------------------------------
namespace StateFactory
{
    std::unique_ptr<engine::IGameState> MakeGameplay(GameContext ctx);
    std::unique_ptr<engine::IGameState> MakePause(GameContext ctx);
    std::unique_ptr<engine::IGameState> MakeInventory(GameContext ctx, InventoryService &inventory, engine::EntityID player);
    std::unique_ptr<engine::IGameState> MakeDialogue(GameContext ctx, std::string text, std::function<void()> onDone = {});
    std::unique_ptr<engine::IGameState> MakeChoice(GameContext ctx, std::string text, std::vector<std::string> labels,
                                           std::function<void(std::size_t)> onChosen);
    std::unique_ptr<engine::IGameState> MakeEvolution(GameContext ctx, EvolutionService &evolution, const EvolutionView &view,
                                              std::function<void(bool evolved)> onDone);
}

} // namespace pokemon_rpg
