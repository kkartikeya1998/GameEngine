#pragma once

#include "game/core/GameContext.h"
#include "game/domain/interaction/IInteractionPresenter.h"

// ---------------------------------------------------------------------------
// StateStackPresenter — IInteractionPresenter on the state stack.
// showDialogue pushes a DialogueState that calls onDone when it is confirmed
// or dismissed, showChoice a ChoiceState that calls onChosen when an option is
// picked. A battle has no screen: it plays in the world (D50).
//
// Owned by GameplayState, declared before its session, which holds a
// reference to it through SessionDeps.
// ---------------------------------------------------------------------------
class StateStackPresenter : public IInteractionPresenter
{
public:
    explicit StateStackPresenter(GameContext ctx) : ctx_(ctx) {}

    void showDialogue(const std::string &text, DoneFn onDone) override;
    void showChoice(const std::string &text, std::vector<std::string> labels, ChosenFn onChosen) override;

private:
    GameContext ctx_;
};
