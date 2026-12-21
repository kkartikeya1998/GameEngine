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
#include "pokemon_rpg/state/UiContext.h"

namespace engine { class AssetDatabase; }

namespace pokemon_rpg
{

class EvolutionService;
class GameSession;
class InventoryService;
struct EvolutionConfig;
struct EvolutionView;
// ---------------------------------------------------------------------------
// StateFactory — centralizes construction of pushable states so callers
// (GameplayState, StateStackPresenter, ...) depend on this interface instead
// of including every concrete state header directly.
// ---------------------------------------------------------------------------
namespace StateFactory
{
    std::unique_ptr<engine::IGameState> makeGameplay(GameContext ctx);
    // `session` is GameplayState's, below the state on the stack; `font` its UI font. Both hand the state
    // only the parts of `ctx` and `session` that it uses (D197).
    std::unique_ptr<engine::IGameState> makeExploration(const GameContext &ctx, GameSession &session);
    std::unique_ptr<engine::IGameState> makeBattle(const GameContext &ctx, GameSession &session, engine::FontHandle font);
    std::unique_ptr<engine::IGameState> makePause(UiContext ui);
    std::unique_ptr<engine::IGameState> makeInventory(UiContext ui, const engine::AssetDatabase &assets,
                                                      InventoryService &inventory, engine::EntityID player);
    // The team of `session`'s player as it is now; `session` is as above.
    std::unique_ptr<engine::IGameState> makeTeam(const GameContext &ctx, GameSession &session);
    std::unique_ptr<engine::IGameState> makeDialogue(UiContext ui, std::string text, std::function<void()> onDone = {});
    std::unique_ptr<engine::IGameState> makeChoice(UiContext ui, std::string text, std::vector<std::string> labels,
                                           std::function<void(std::size_t)> onChosen);
    std::unique_ptr<engine::IGameState> makeEvolution(UiContext ui, const EvolutionConfig &timing,
                                              EvolutionService &evolution, const EvolutionView &view,
                                              std::function<void(bool evolved)> onDone);
}

} // namespace pokemon_rpg
