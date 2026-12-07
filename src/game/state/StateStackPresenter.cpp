#include "game/state/StateStackPresenter.h"

#include "engine/logging/Logger.h"
#include "game/state/StateFactory.h"

void StateStackPresenter::showDialogue(const std::string &text, DoneFn onDone)
{
    // Applied at the end of the current StateMachine::Update.
    ctx_.engine.states.Push(StateFactory::MakeDialogue(ctx_, text, std::move(onDone)));
}

void StateStackPresenter::startBattle(const std::string &trainerId, DoneFn onDone)
{
    // TODO: BattleState doesn't exist. Finishing at once keeps scripts with a
    // battle step running end to end.
    LOG_DEBUG("StateStackPresenter: battle against '" + trainerId + "' stubbed, finished at once");
    if (onDone)
        onDone();
}
