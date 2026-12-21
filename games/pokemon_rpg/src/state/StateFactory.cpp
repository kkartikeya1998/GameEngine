#include "pokemon_rpg/state/StateFactory.h"
#include "pokemon_rpg/session/GameSession.h"
#include "pokemon_rpg/state/BattleState.h"
#include "pokemon_rpg/state/PauseState.h"
#include "pokemon_rpg/state/InventoryState.h"
#include "pokemon_rpg/state/ChoiceState.h"
#include "pokemon_rpg/state/DialogueState.h"
#include "pokemon_rpg/state/EvolutionState.h"
#include "pokemon_rpg/state/ExplorationState.h"
#include "pokemon_rpg/state/GameplayState.h"
#include "pokemon_rpg/state/TeamState.h"

namespace pokemon_rpg
{
using engine::AssetDatabase;
using engine::EntityID;
using engine::FontHandle;
using engine::IGameState;

namespace StateFactory
{
    std::unique_ptr<IGameState> makeGameplay(GameContext ctx)
    {
        return std::make_unique<GameplayState>(ctx);
    }

    std::unique_ptr<IGameState> makeExploration(const GameContext &ctx, GameSession &session)
    {
        return std::make_unique<ExplorationState>(uiContextOf(ctx), ctx.engine.assets, session, session.playerInput(),
                                                  session.inventory(),
                                                  // The context is only references, to what outlives every state.
                                                  [ctx, &session] { return makeTeam(ctx, session); });
    }

    std::unique_ptr<IGameState> makeBattle(const GameContext &ctx, GameSession &session, FontHandle font)
    {
        return std::make_unique<BattleState>(uiContextOf(ctx), ctx.engine.assets, ctx.events, ctx.config, session,
                                             session.playerInput(), session.inventory(), font);
    }

    std::unique_ptr<IGameState> makePause(UiContext ui)
    {
        return std::make_unique<PauseState>(ui);
    }

    std::unique_ptr<IGameState> makeInventory(UiContext ui, const AssetDatabase &assets, InventoryService &inventory,
                                              EntityID player)
    {
        return std::make_unique<InventoryState>(ui, assets, inventory, player);
    }

    std::unique_ptr<IGameState> makeTeam(const GameContext &ctx, GameSession &session)
    {
        return std::make_unique<TeamState>(uiContextOf(ctx), ctx.engine.assets, ctx.config, ctx.sessionContent,
                                           session.party(), session.player(),
                                           [&session](std::size_t index) { return session.changeLeader(index); });
    }

    std::unique_ptr<IGameState> makeDialogue(UiContext ui, std::string text, std::function<void()> onDone)
    {
        return std::make_unique<DialogueState>(ui, std::move(text), std::move(onDone));
    }

    std::unique_ptr<IGameState> makeChoice(UiContext ui, std::string text, std::vector<std::string> labels,
                                           std::function<void(std::size_t)> onChosen)
    {
        return std::make_unique<ChoiceState>(ui, std::move(text), std::move(labels), std::move(onChosen));
    }

    std::unique_ptr<IGameState> makeEvolution(UiContext ui, const EvolutionConfig &timing,
                                              EvolutionService &evolution, const EvolutionView &view,
                                              std::function<void(bool evolved)> onDone)
    {
        return std::make_unique<EvolutionState>(ui, timing, evolution, view, std::move(onDone));
    }
}

} // namespace pokemon_rpg
