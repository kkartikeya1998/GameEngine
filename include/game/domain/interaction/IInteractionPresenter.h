#pragma once

#include <functional>
#include <string>

// ---------------------------------------------------------------------------
// IInteractionPresenter — the port through which InteractionDirector shows
// things to the player (ARCHITECTURE 3.2, 5.4). Declared in domain/,
// implemented in state/ (StateStackPresenter), so the director never
// includes a state or UI header.
//
// Each call starts something the script waits on; the presenter calls onDone
// exactly once when it is over. onDone may be called later (a dialogue the
// player confirms) or before the call returns (the battle stub). The director
// guards both cases, so a presenter need not defer.
// ---------------------------------------------------------------------------
class IInteractionPresenter
{
public:
    using DoneFn = std::function<void()>;

    virtual ~IInteractionPresenter() = default;

    virtual void showDialogue(const std::string &text, DoneFn onDone) = 0;
    virtual void startBattle(const std::string &trainerId, DoneFn onDone) = 0;
};
