#include "game/state/StateStackPresenter.h"

#include "game/domain/progression/EvolutionService.h"
#include "game/state/StateFactory.h"

void StateStackPresenter::showDialogue(const std::string &text, IInteractionPresenter::DoneFn onDone)
{
    // Applied at the end of the current StateMachine::Update.
    ctx_.engine.states.Push(StateFactory::MakeDialogue(ctx_, text, std::move(onDone)));
}

void StateStackPresenter::showChoice(const std::string &text, std::vector<std::string> labels, ChosenFn onChosen)
{
    ctx_.engine.states.Push(StateFactory::MakeChoice(ctx_, text, std::move(labels), std::move(onChosen)));
}

void StateStackPresenter::showEvolution(EvolutionService &evolution, const EvolutionView &view,
                                        IEvolutionPresenter::DoneFn onDone)
{
    onDone(evolution.commit(view.entity));
}
