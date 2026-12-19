#pragma once

#include "pokemon_rpg/core/GameContext.h"
#include "pokemon_rpg/domain/interaction/IInteractionPresenter.h"
#include "pokemon_rpg/domain/progression/IEvolutionPresenter.h"

namespace pokemon_rpg
{
// ---------------------------------------------------------------------------
// StateStackPresenter — IInteractionPresenter and IEvolutionPresenter on the
// state stack. showDialogue pushes a DialogueState that calls onDone when it
// is confirmed or dismissed, showChoice a ChoiceState that calls onChosen when
// an option is picked. A battle isn't shown through it:
// GameplayState opens BattleState by itself (D182).
// showEvolution (E09) pushes "What? <Name> is evolving!", then the
// EvolutionState, then "Congratulations! Your <Name> evolved into <Into>!" or
// "Huh? <Name> stopped evolving!", and calls onDone(evolved) when that closes.
//
// Owned by GameplayState, declared before its session, which holds a
// reference to it through SessionDeps.
// ---------------------------------------------------------------------------
class StateStackPresenter : public IInteractionPresenter, public IEvolutionPresenter
{
public:
    explicit StateStackPresenter(GameContext ctx) : ctx_(ctx) {}

    void showDialogue(const std::string &text, IInteractionPresenter::DoneFn onDone) override;
    void showChoice(const std::string &text, std::vector<std::string> labels, ChosenFn onChosen) override;
    void showEvolution(EvolutionService &evolution, const EvolutionView &view,
                       IEvolutionPresenter::DoneFn onDone) override;

private:
    GameContext ctx_;
};

} // namespace pokemon_rpg
