#pragma once
// A scripted IInteractionPresenter for tests: records what the director asks
// to show and keeps the onDone callbacks, so a test decides when a dialogue
// ends. Battles finish at once, as StateStackPresenter's stub does. Choices
// wait until the test picks an option.
#include <cstddef>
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

    void showChoice(const std::string &text, std::vector<std::string> labels, ChosenFn onChosen) override
    {
        choices.push_back({text, std::move(labels)});
        everyChoice.push_back(onChosen);
        pendingChoices_.push_back(std::move(onChosen));
    }

    // Picks option `index` of the oldest open choice (as the player). Returns
    // false if none is open.
    bool choose(std::size_t index)
    {
        if (pendingChoices_.empty())
            return false;
        ChosenFn chosen = std::move(pendingChoices_.front());
        pendingChoices_.erase(pendingChoices_.begin());
        chosen(index);
        return true;
    }

    std::size_t openChoices() const { return pendingChoices_.size(); }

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
    struct Choice
    {
        std::string text;
        std::vector<std::string> labels;
    };
    std::vector<Choice> choices; // every choice shown, in order
    std::vector<ChosenFn> everyChoice; // a copy of every onChosen, for tests that misbehave on purpose

private:
    std::vector<DoneFn> pending_;
    std::vector<ChosenFn> pendingChoices_;
};
