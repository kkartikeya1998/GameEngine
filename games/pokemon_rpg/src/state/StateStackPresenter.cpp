#include "pokemon_rpg/state/StateStackPresenter.h"

#include <format>
#include <string>
#include <utility>

#include "engine/state/StateMachine.h"
#include "pokemon_rpg/domain/progression/EvolutionService.h"
#include "pokemon_rpg/state/StateFactory.h"

namespace pokemon_rpg
{
void StateStackPresenter::showDialogue(const std::string &text, IInteractionPresenter::DoneFn onDone)
{
    // Applied at the end of the current StateMachine::update.
    ui_.states.push(StateFactory::makeDialogue(ui_, text, std::move(onDone)));
}

void StateStackPresenter::showChoice(const std::string &text, std::vector<std::string> labels, ChosenFn onChosen)
{
    ui_.states.push(StateFactory::makeChoice(ui_, text, std::move(labels), std::move(onChosen)));
}

void StateStackPresenter::showEvolution(EvolutionService &evolution, const EvolutionView &view,
                                        IEvolutionPresenter::DoneFn onDone)
{
    // "What? X is evolving!" -> the animation -> the closing line, then onDone.
    // The service is the session's; the token guards the step from the first
    // dialogue to the screen (EvolutionState checks it from then on).
    // The callbacks run after this call, so they copy the context.
    ui_.states.push(StateFactory::makeDialogue(
        ui_, std::format("What? {} is evolving!", view.fromName),
        [ui = ui_, &timing = timing_, &evolution, token = evolution.token(), view, onDone = std::move(onDone)]() mutable
        {
            if (token.expired())
            {
                onDone(false);
                return;
            }
            ui.states.push(StateFactory::makeEvolution(
                ui, timing, evolution, view, [ui, view, onDone = std::move(onDone)](bool evolved) mutable
                {
                    const std::string line =
                        evolved ? std::format("Congratulations! Your {} evolved into {}!", view.fromName, view.intoName)
                                : std::format("Huh? {} stopped evolving!", view.fromName);
                    ui.states.push(
                        StateFactory::makeDialogue(ui, line, [onDone = std::move(onDone), evolved] { onDone(evolved); }));
                }));
        }));
}

} // namespace pokemon_rpg
