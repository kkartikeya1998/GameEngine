#pragma once
// A scripted IInteractionPresenter for tests: records what the director asks
// to show and keeps the onDone callbacks, so a test decides when a dialogue
// ends. Battles finish at once, as StateStackPresenter's stub does.
#include <string>
#include <utility>
#include <vector>

#include "game/domain/interaction/IInteractionPresenter.h"

class TestPresenter : public IInteractionPresenter
{
public:
    void showDialogue(const std::string &text, DoneFn onDone) override
    {
        dialogues.push_back(text);
        pending_.push_back(std::move(onDone));
    }

    void startBattle(const std::string &trainerId, DoneFn onDone) override
    {
        battles.push_back(trainerId);
        onDone();
    }

    // Ends the oldest open dialogue (as the player confirming it). Returns
    // false if none is open.
    bool finishDialogue()
    {
        if (pending_.empty())
            return false;
        DoneFn done = std::move(pending_.front());
        pending_.erase(pending_.begin());
        done();
        return true;
    }

    std::size_t openDialogues() const { return pending_.size(); }

    std::vector<std::string> dialogues; // every text shown, in order
    std::vector<std::string> battles;   // every trainer id, in order

private:
    std::vector<DoneFn> pending_;
};
