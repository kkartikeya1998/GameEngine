#pragma once
// A scripted IInteractionPresenter and IEvolutionPresenter for tests: records
// what the director asks to show and keeps the onDone callbacks, so a test
// decides when a dialogue ends. Choices wait until the test picks an option,
// evolutions until it finishes or cancels them.
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "pokemon_rpg/domain/interaction/IInteractionPresenter.h"
#include "pokemon_rpg/domain/progression/EvolutionService.h"
#include "pokemon_rpg/domain/progression/IEvolutionPresenter.h"

namespace pokemon_rpg
{
class TestPresenter : public IInteractionPresenter, public IEvolutionPresenter
{
public:
    using DoneFn = IInteractionPresenter::DoneFn;

    void showDialogue(const std::string &text, DoneFn onDone) override
    {
        dialogues.push_back(text);
        pending_.push_back(std::move(onDone));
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

    void showEvolution(EvolutionService &evolution, const EvolutionView &view,
                       IEvolutionPresenter::DoneFn onDone) override
    {
        evolutions.push_back(view);
        pendingEvolutions_.push_back({&evolution, view.entity, std::move(onDone)});
    }

    // Ends the oldest open evolution (as its screen would): commit, or with
    // `evolve` false cancel, then onDone. Returns false if none is open.
    bool finishEvolution(bool evolve = true)
    {
        if (pendingEvolutions_.empty())
            return false;
        OpenEvolution open = std::move(pendingEvolutions_.front());
        pendingEvolutions_.erase(pendingEvolutions_.begin());
        bool evolved = false;
        if (evolve)
            evolved = open.service->commit(open.entity);
        else
            open.service->cancel(open.entity);
        open.onDone(evolved);
        return true;
    }

    std::size_t openEvolutions() const { return pendingEvolutions_.size(); }

    std::vector<std::string> dialogues; // every text shown, in order
    struct Choice
    {
        std::string text;
        std::vector<std::string> labels;
    };
    std::vector<Choice> choices; // every choice shown, in order
    std::vector<ChosenFn> everyChoice; // a copy of every onChosen, for tests that misbehave on purpose
    std::vector<EvolutionView> evolutions; // every evolution shown, in order

private:
    std::vector<DoneFn> pending_;
    std::vector<ChosenFn> pendingChoices_;
    struct OpenEvolution
    {
        EvolutionService *service; // the session's; the test keeps it alive until it finishes
        engine::EntityID entity;
        IEvolutionPresenter::DoneFn onDone;
    };
    std::vector<OpenEvolution> pendingEvolutions_;
};

} // namespace pokemon_rpg
