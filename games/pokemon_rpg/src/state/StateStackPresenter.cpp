#include "pokemon_rpg/state/StateStackPresenter.h"

#include <format>
#include <string>
#include <utility>

#include "pokemon_rpg/domain/progression/EvolutionService.h"
#include "pokemon_rpg/state/StateFactory.h"

namespace pokemon_rpg
{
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
    // "What? X is evolving!" -> the animation -> the closing line, then onDone.
    // The service is the session's; the token guards the step from the first
    // dialogue to the screen (EvolutionState checks it from then on).
    GameContext ctx = ctx_;
    ctx_.engine.states.Push(StateFactory::MakeDialogue(
        ctx_, std::format("What? {} is evolving!", view.fromName),
        [ctx, &evolution, token = evolution.token(), view, onDone = std::move(onDone)]() mutable
        {
            if (token.expired())
            {
                onDone(false);
                return;
            }
            ctx.engine.states.Push(StateFactory::MakeEvolution(
                ctx, evolution, view, [ctx, view, onDone = std::move(onDone)](bool evolved) mutable
                {
                    const std::string line =
                        evolved ? std::format("Congratulations! Your {} evolved into {}!", view.fromName, view.intoName)
                                : std::format("Huh? {} stopped evolving!", view.fromName);
                    ctx.engine.states.Push(
                        StateFactory::MakeDialogue(ctx, line, [onDone = std::move(onDone), evolved] { onDone(evolved); }));
                }));
        }));
}

} // namespace pokemon_rpg
