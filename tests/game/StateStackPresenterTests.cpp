// Tests for StateStackPresenter (game/state/StateStackPresenter.h), the
// IInteractionPresenter adapter on the state stack: dialogues are pushed as
// DialogueState and report back through onDone; choices are pushed as
// ChoiceState and report the picked option; battles are stubbed.
// DialogueState::finish() and ChoiceState::handle() stand in for the player
// (input comes from the real keyboard).
#include <doctest/doctest.h>

#include <cstddef>
#include <memory>
#include <vector>

#include "TestSession.h"
#include "engine/events/EventBus.h"
#include "engine/input/InputManager.h"
#include "engine/state/StateMachine.h"
#include "engine/time/FrameTime.h"
#include "engine/time/GameClock.h"
#include "game/core/ContentManifest.h"
#include "game/core/GameConfig.h"
#include "game/core/GameContext.h"
#include "game/core/Random.h"
#include "game/state/ChoiceState.h"
#include "game/state/DialogueState.h"
#include "game/state/StateStackPresenter.h"

namespace
{
    struct Fixture
    {
        TestSession session;
        InputManager input;
        StateMachine<IGameState> states;
        GameClock clock;
        ResourceCache resources{session.assets.resolver()};
        EventBus events;
        GameConfig config;
        ContentManifest content; // no font: the overlays are never rendered here
        GameContext ctx{EngineServices{input, session.assets, states, clock, resources}, events, config, session.random, content,
                        session.content};
        StateStackPresenter presenter{ctx};

        DialogueState *topDialogue() const { return dynamic_cast<DialogueState *>(states.Top()); }
        ChoiceState *topChoice() const { return dynamic_cast<ChoiceState *>(states.Top()); }

        // Pushes a Yes / Maybe / No choice; picked options go to `chosen`.
        ChoiceState *showChoice(std::vector<std::size_t> &chosen)
        {
            presenter.showChoice("Trade?", {"Yes", "Maybe", "No"}, [&chosen](std::size_t i) { chosen.push_back(i); });
            applyStack();
            REQUIRE(topChoice() != nullptr);
            return topChoice();
        }

        // Applies queued stack operations, as the end of a frame's Update does.
        void applyStack() { states.Update(FrameTime{}); }
    };
}

TEST_SUITE("StateStackPresenter")
{
    TEST_CASE("showDialogue pushes a dialogue that calls onDone once when it finishes")
    {
        Fixture f;
        int done = 0;
        f.presenter.showDialogue("Hello.", [&] { ++done; });
        CHECK(f.states.Empty()); // pushes are deferred to the end of Update
        f.applyStack();
        DialogueState *dialogue = f.topDialogue();
        REQUIRE(dialogue != nullptr);

        dialogue->finish();
        CHECK(done == 1);
        dialogue->finish(); // a second confirm in the same frame
        CHECK(done == 1);

        f.applyStack();
        CHECK(f.states.Empty());
    }

    TEST_CASE("a dialogue pushed from onDone replaces the finished one in the same Update")
    {
        Fixture f;
        f.presenter.showDialogue("First.", [&] { f.presenter.showDialogue("Second.", {}); });
        f.applyStack();
        DialogueState *first = f.topDialogue();
        REQUIRE(first != nullptr);

        first->finish(); // queues Pop, then onDone queues Push
        f.applyStack();

        REQUIRE(f.topDialogue() != nullptr); // the second dialogue, with no frame in between
        f.states.Pop();
        f.applyStack();
        CHECK(f.states.Empty()); // only one dialogue was on the stack
    }

    TEST_CASE("startBattle is a stub that finishes at once and pushes nothing")
    {
        Fixture f;
        int done = 0;
        f.presenter.startBattle("rival", [&] { ++done; });
        CHECK(done == 1);
        f.applyStack();
        CHECK(f.states.Empty());
    }

    TEST_CASE("showChoice pushes a choice that starts on the first option and reports the picked one once")
    {
        Fixture f;
        std::vector<std::size_t> chosen;
        ChoiceState *choice = f.showChoice(chosen);
        CHECK(choice->selected() == 0);

        choice->handle(MenuContext{.navigateDown = true});
        CHECK(choice->selected() == 1);
        CHECK(chosen.empty());
        choice->handle(MenuContext{.confirm = true});
        CHECK(chosen == std::vector<std::size_t>{1});
        choice->handle(MenuContext{.confirm = true}); // a second confirm in the same frame
        CHECK(chosen == std::vector<std::size_t>{1});

        f.applyStack();
        CHECK(f.states.Empty());
    }

    TEST_CASE("the cursor wraps both ways")
    {
        Fixture f;
        std::vector<std::size_t> chosen;
        ChoiceState *choice = f.showChoice(chosen);
        choice->handle(MenuContext{.navigateUp = true});
        CHECK(choice->selected() == 2);
        choice->handle(MenuContext{.navigateDown = true});
        CHECK(choice->selected() == 0);
    }

    TEST_CASE("cancelling picks the last option, wherever the cursor is")
    {
        Fixture f;
        std::vector<std::size_t> chosen;
        ChoiceState *choice = f.showChoice(chosen);
        choice->handle(MenuContext{.navigateDown = true});
        choice->handle(MenuContext{.cancel = true});
        CHECK(chosen == std::vector<std::size_t>{2});
    }
}
