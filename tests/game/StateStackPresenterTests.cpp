// Tests for StateStackPresenter (game/state/StateStackPresenter.h), the
// IInteractionPresenter adapter on the state stack: dialogues are pushed as
// DialogueState and report back through onDone; battles are stubbed.
// DialogueState::finish() stands in for the player confirming (input comes
// from the real keyboard).
#include <doctest/doctest.h>

#include <memory>

#include "TestAssets.h"
#include "engine/events/EventBus.h"
#include "engine/input/InputManager.h"
#include "engine/state/StateMachine.h"
#include "engine/time/FrameTime.h"
#include "engine/time/GameClock.h"
#include "game/core/ContentManifest.h"
#include "game/core/GameConfig.h"
#include "game/core/GameContext.h"
#include "game/core/Random.h"
#include "game/state/DialogueState.h"
#include "game/state/StateStackPresenter.h"

namespace
{
    struct Fixture
    {
        std::unique_ptr<AssetDatabase> assets = TestAssets::makeItemAssets();
        InputManager input;
        StateMachine<IGameState> states;
        GameClock clock;
        ResourceCache resources{assets->resolver()};
        EventBus events;
        GameConfig config;
        Random random{1};
        ContentManifest content; // no files: the overlays are never rendered here
        GameContext ctx{EngineServices{input, *assets, states, clock, resources}, events, config, random, content};
        StateStackPresenter presenter{ctx};

        DialogueState *topDialogue() const { return dynamic_cast<DialogueState *>(states.Top()); }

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
}
