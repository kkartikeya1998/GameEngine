#pragma once

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

// ---------------------------------------------------------------------------
// IInteractionPresenter — the port through which InteractionDirector shows
// things to the player (ARCHITECTURE 3.2, 5.4). Declared in domain/,
// implemented in state/ (StateStackPresenter), so the director never
// includes a state or UI header.
//
// Each call starts something the script waits on; the presenter calls onDone
// (or onChosen) exactly once when it is over. onDone may be called later (a dialogue the
// player confirms) or before the call returns (the battle stub). The director
// guards both cases, so a presenter need not defer.
// ---------------------------------------------------------------------------
class IInteractionPresenter
{
public:
    using DoneFn = std::function<void()>;
    // The index into the labels of the option the player picked.
    using ChosenFn = std::function<void(std::size_t index)>;

    virtual ~IInteractionPresenter() = default;

    virtual void showDialogue(const std::string &text, DoneFn onDone) = 0;
    virtual void startBattle(const std::string &trainerId, DoneFn onDone) = 0;
    // Shows `text` with the options `labels` (at least two) and calls onChosen
    // with the index of the one the player picks. Cancelling picks the last.
    virtual void showChoice(const std::string &text, std::vector<std::string> labels, ChosenFn onChosen) = 0;
};
