#pragma once

#include "pokemon_rpg/domain/interaction/IInteractionPresenter.h"
#include "pokemon_rpg/domain/progression/IEvolutionPresenter.h"
#include "pokemon_rpg/state/UiContext.h"

namespace pokemon_rpg
{
struct EvolutionConfig;

// ---------------------------------------------------------------------------
// StateStackPresenter — IInteractionPresenter and IEvolutionPresenter on the
// state stack. showDialogue pushes a DialogueState that calls onDone when it
// is confirmed or dismissed, showChoice a ChoiceState that calls onChosen when
// an option is picked. A battle isn't shown through it:
// GameplayState puts BattleState in control by itself (D182).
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
    // `evolution` (the animation's timing) is GameConfig's, PokemonGame's, which outlives every state.
    StateStackPresenter(UiContext ui, const EvolutionConfig &evolution) : ui_(ui), timing_(evolution) {}

    void showDialogue(const std::string &text, IInteractionPresenter::DoneFn onDone) override;
    void showChoice(const std::string &text, std::vector<std::string> labels, ChosenFn onChosen) override;
    void showEvolution(EvolutionService &evolution, const EvolutionView &view,
                       IEvolutionPresenter::DoneFn onDone) override;

private:
    UiContext ui_;
    const EvolutionConfig &timing_;
};

} // namespace pokemon_rpg
