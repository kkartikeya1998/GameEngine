// Tests for StateStackPresenter (pokemon_rpg/state/StateStackPresenter.h), the
// IInteractionPresenter adapter on the state stack: dialogues are pushed as
// DialogueState and report back through onDone; choices are pushed as
// ChoiceState and report the picked option.
// E09: showEvolution's dialogues around the EvolutionState, with a real
// EvolutionService on the larva -> moth species of fixtures/evolving/.
// DialogueState::finish(), ChoiceState::handle() and EvolutionState::cancel()
// stand in for the player (input comes from the real keyboard).
#include <doctest/doctest.h>

#include <cstddef>
#include <initializer_list>
#include <memory>
#include <vector>

#include "FrameRecorder.h"
#include "TestSession.h"
#include "engine/events/EventBus.h"
#include "engine/input/InputManager.h"
#include "engine/render/RenderSystem.h"
#include "engine/resources/ResourceCache.h"
#include "engine/state/StateMachine.h"
#include "engine/time/FrameTime.h"
#include "engine/time/GameClock.h"
#include "engine/utility/Random.h"
#include "pokemon_rpg/core/ContentManifest.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/core/GameContext.h"
#include "pokemon_rpg/state/ChoiceState.h"
#include "pokemon_rpg/state/DialogueState.h"
#include "pokemon_rpg/state/EvolutionState.h"
#include "engine/ecs/Registry.h"
#include "pokemon_rpg/content/metadata/Species.h"
#include "pokemon_rpg/domain/health/HealthService.h"
#include "pokemon_rpg/domain/progression/EvolutionService.h"
#include "pokemon_rpg/domain/progression/EvolutionTimeline.h"
#include "pokemon_rpg/ecs/battle/CreatureComponent.h"
#include "pokemon_rpg/ecs/graphics/SpriteFlashComponent.h"
#include "pokemon_rpg/state/StateStackPresenter.h"

namespace pokemon_rpg
{
using engine::AssetHandle;
using engine::EngineServices;
using engine::EntityID;
using engine::EventBus;
using engine::FrameTime;
using engine::GameClock;
using engine::IGameState;
using engine::InputManager;
using engine::Key;
using engine::KeyBindings;
using engine::Registry;
using engine::RenderSystem;
using engine::ResourceCache;
using engine::StateMachine;
using engine::WindowEvent;

namespace
{
    struct Fixture
    {
        TestSession session{TestSession::kEvolutions};
        InputManager input;
        StateMachine<IGameState> states;
        GameClock clock;
        ResourceCache resources{session.assets.resolver()};
        EventBus events;
        GameConfig config;
        ContentManifest content; // no font: only the test of the font draws an overlay
        GameContext ctx{EngineServices{input, session.assets, states, clock, resources}, events, config, session.random, content,
                        session.content};
        StateStackPresenter presenter{uiContextOf(ctx), config.evolution};

        DialogueState *topDialogue() const { return dynamic_cast<DialogueState *>(states.top()); }
        ChoiceState *topChoice() const { return dynamic_cast<ChoiceState *>(states.top()); }

        // Pushes a Yes / Maybe / No choice; picked options go to `chosen`.
        ChoiceState *showChoice(std::vector<std::size_t> &chosen)
        {
            presenter.showChoice("Trade?", {"Yes", "Maybe", "No"}, [&chosen](std::size_t i) { chosen.push_back(i); });
            applyStack();
            REQUIRE(topChoice() != nullptr);
            return topChoice();
        }

        // Applies queued stack operations, as the end of a frame's update does.
        void applyStack() { states.update(FrameTime{}); }

        EvolutionState *topEvolution() const { return dynamic_cast<EvolutionState *>(states.top()); }
    };

    // A level 7 larva in its own registry, with an EvolutionService over it.
    struct EvolvingFixture : Fixture
    {
        Registry registry;
        HealthService health{registry};
        int formsApplied = 0;
        EvolutionService evolution{registry, health, session.assets, events,
                                   [this](EntityID, const std::string &) { ++formsApplied; }};
        EntityID larva = makeLarva();
        std::vector<bool> done; // every onDone(evolved)

        EntityID makeLarva()
        {
            const EntityID id = registry.create();
            registry.add<CreatureComponent>(id, session.assets.handle<Species>("larva"), 7);
            return id;
        }

        // Shows the evolution and confirms "What? Larva is evolving!"; returns the screen.
        EvolutionState *startEvolution()
        {
            const auto view = evolution.prepare(larva);
            REQUIRE(view.has_value());
            presenter.showEvolution(evolution, *view, [this](bool evolved) { done.push_back(evolved); });
            applyStack();
            REQUIRE(topDialogue() != nullptr);
            CHECK(topDialogue()->text() == "What? Larva is evolving!");
            topDialogue()->finish();
            applyStack();
            REQUIRE(topEvolution() != nullptr);
            return topEvolution();
        }

        AssetHandle<Species> species() const { return registry.get<CreatureComponent>(larva)->species; }
    };
}

TEST_SUITE("StateStackPresenter")
{
    TEST_CASE("showDialogue pushes a dialogue that calls onDone once when it finishes")
    {
        Fixture f;
        int done = 0;
        f.presenter.showDialogue("Hello.", [&] { ++done; });
        CHECK(f.states.empty()); // pushes are deferred to the end of update
        f.applyStack();
        DialogueState *dialogue = f.topDialogue();
        REQUIRE(dialogue != nullptr);

        dialogue->finish();
        CHECK(done == 1);
        dialogue->finish(); // a second confirm in the same frame
        CHECK(done == 1);

        f.applyStack();
        CHECK(f.states.empty());
    }

    TEST_CASE("a dialogue pushed from onDone replaces the finished one in the same update")
    {
        Fixture f;
        f.presenter.showDialogue("First.", [&] { f.presenter.showDialogue("Second.", {}); });
        f.applyStack();
        DialogueState *first = f.topDialogue();
        REQUIRE(first != nullptr);

        first->finish(); // queues pop, then onDone queues push
        f.applyStack();

        REQUIRE(f.topDialogue() != nullptr); // the second dialogue, with no frame in between
        f.states.pop();
        f.applyStack();
        CHECK(f.states.empty()); // only one dialogue was on the stack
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
        CHECK(f.states.empty());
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

    TEST_CASE("showEvolution: the opening line, the animation that commits, then the congratulations, then onDone")
    {
        EvolvingFixture f;
        EvolutionState *screen = f.startEvolution();
        CHECK(f.registry.has<SpriteFlashComponent>(f.larva)); // onEnter: the old form at white 0
        CHECK(f.done.empty());

        const float duration = EvolutionTimeline::duration(f.config.evolution);
        for (float t = 0.f; t < duration + 1.f && f.topEvolution() == screen; t += 1.f / 60.f)
        {
            screen->advance(1.f / 60.f);
            if (screen->animation().finished())
                break;
        }
        REQUIRE(screen->animation().finished());
        CHECK(f.species() == f.session.assets.handle<Species>("moth"));
        CHECK_FALSE(f.registry.has<SpriteFlashComponent>(f.larva));
        CHECK(f.formsApplied > 5); // the start, every swap and the commit
        f.applyStack();

        REQUIRE(f.topDialogue() != nullptr);
        CHECK(f.topDialogue()->text() == "Congratulations! Your Larva evolved into Moth!");
        CHECK(f.done.empty()); // onDone waits for the closing line
        f.topDialogue()->finish();
        CHECK(f.done == std::vector<bool>{true});
        f.applyStack();
        CHECK(f.states.empty());
    }

    TEST_CASE("showEvolution: a cancel ends with the old species and \"Huh? Larva stopped evolving!\"")
    {
        EvolvingFixture f;
        EvolutionState *screen = f.startEvolution();
        screen->advance(f.config.evolution.fadeIn + 0.1f); // white, mid-swap
        screen->cancel();
        screen->advance(f.config.evolution.fadeOut + 0.1f);
        REQUIRE(screen->animation().finished());
        CHECK(f.species() == f.session.assets.handle<Species>("larva"));
        CHECK_FALSE(f.registry.has<SpriteFlashComponent>(f.larva));
        f.applyStack();

        REQUIRE(f.topDialogue() != nullptr);
        CHECK(f.topDialogue()->text() == "Huh? Larva stopped evolving!");
        f.topDialogue()->finish();
        CHECK(f.done == std::vector<bool>{false});
        f.applyStack();
        CHECK(f.states.empty());
    }

    TEST_CASE("an overlay loads the UI font when it is first drawn, once for all of them (D196)")
    {
        Fixture f;
        f.content.uiFont = "no_such_font.ttf"; // the placeholder: a load that fails counts as one
        Frame frame;
        RenderSystem renderSystem{std::make_unique<FrameRecorder>(frame), f.resources, TestSession::kTileSize};

        f.presenter.showDialogue("Hello.", {});
        f.applyStack();
        REQUIRE(f.topDialogue() != nullptr);
        f.applyStack(); // a frame that isn't drawn
        CHECK(f.resources.fileLoads() == 0);
        f.states.render(renderSystem, FrameTime{});
        f.states.render(renderSystem, FrameTime{});
        CHECK(f.resources.fileLoads() == 1);

        std::vector<std::size_t> chosen;
        (void)f.showChoice(chosen);
        f.states.render(renderSystem, FrameTime{});
        CHECK(f.resources.fileLoads() == 1);
    }

    TEST_CASE("the evolution screen cancels on Escape and C, and on nothing else")
    {
        const KeyBindings<EvolutionIntent> bindings = EvolutionState::defaultBindings();
        auto pressed = [&bindings](std::initializer_list<Key> keys)
        {
            InputManager input;
            input.beginFrame();
            for (Key key : keys)
                input.handleEvent(WindowEvent::KeyPressed{key});
            return bindings.poll(input).cancel;
        };
        CHECK(pressed({Key::Escape}));
        CHECK(pressed({Key::C}));
        CHECK_FALSE(pressed({Key::E}));
        CHECK_FALSE(pressed({}));
    }
}

} // namespace pokemon_rpg
