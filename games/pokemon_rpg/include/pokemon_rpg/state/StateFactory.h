#pragma once

#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include "engine/ecs/EntityID.h"
#include "engine/resources/ResourceHandles.h"
#include "pokemon_rpg/core/GameContext.h"
#include "engine/state/IGameState.h"

namespace pokemon_rpg
{

class EvolutionService;
class GameSession;
class InventoryService;
struct EvolutionView;
// ---------------------------------------------------------------------------
// StateFactory — centralizes construction of pushable states so callers
// (GameplayState, StateStackPresenter, ...) depend on this interface instead
// of including every concrete state header directly.
// ---------------------------------------------------------------------------
namespace StateFactory
{
    std::unique_ptr<engine::IGameState> makeGameplay(GameContext ctx);
    // `session` is GameplayState's, below the battle's state on the stack; `font` its UI font.
    std::unique_ptr<engine::IGameState> makeBattle(GameContext ctx, GameSession &session, engine::FontHandle font);
    std::unique_ptr<engine::IGameState> makePause(GameContext ctx);
    std::unique_ptr<engine::IGameState> makeInventory(GameContext ctx, InventoryService &inventory, engine::EntityID player);
    std::unique_ptr<engine::IGameState> makeDialogue(GameContext ctx, std::string text, std::function<void()> onDone = {});
    std::unique_ptr<engine::IGameState> makeChoice(GameContext ctx, std::string text, std::vector<std::string> labels,
                                           std::function<void(std::size_t)> onChosen);
    std::unique_ptr<engine::IGameState> makeEvolution(GameContext ctx, EvolutionService &evolution, const EvolutionView &view,
                                              std::function<void(bool evolved)> onDone);
}

} // namespace pokemon_rpg
