#pragma once

#include "game/core/GameContext.h"
#include "game/domain/interaction/IInteractionPresenter.h"
#include "game/domain/progression/IEvolutionPresenter.h"

// ---------------------------------------------------------------------------
// StateStackPresenter — IInteractionPresenter and IEvolutionPresenter on the
// state stack. showDialogue pushes a DialogueState that calls onDone when it
// is confirmed or dismissed, showChoice a ChoiceState that calls onChosen when
// an option is picked. A battle has no screen: it plays in the world (D50).
// showEvolution commits at once, without an animation (the evolution screen
// comes in exp_evo E09).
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
