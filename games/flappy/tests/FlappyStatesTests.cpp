// Flappy's state flow (flappy/state) on the engine's StateMachine, driven by
// InputManager key events. update only: no window, no RenderSystem.
#include <doctest/doctest.h>

#include <vector>

#include "engine/assets/AssetDatabase.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/events/EventBus.h"
#include "engine/input/InputManager.h"
#include "engine/resources/ResourceCache.h"
#include "engine/state/StateMachine.h"
#include "engine/time/GameClock.h"
#include "engine/utility/Random.h"
#include "flappy/content/FlappyTuning.h"
#include "flappy/core/FlappyConfig.h"
#include "flappy/domain/IBestScoreStore.h"
#include "flappy/domain/ScoreService.h"
#include "flappy/state/FlappyStates.h"

namespace flappy
{
using engine::AssetDatabase;
using engine::EngineConfig;
using engine::EngineServices;
using engine::EventBus;
using engine::FontHandle;
using engine::FrameTime;
using engine::GameClock;
using engine::IGameState;
using engine::InputManager;
using engine::Key;
using engine::PositionComponent;
using engine::Random;
using engine::ResourceCache;
using engine::StateMachine;
using engine::WindowEvent;

namespace
{
    class FakeStore : public IBestScoreStore
    {
    public:
        int load() override { return 0; }
        void save(int best) override { saves.push_back(best); }
        std::vector<int> saves;
    };

    // What Application and FlappyGame own, in their order.
    struct Harness
    {
        Harness() : assets(EngineConfig{}), resources(assets.resolver())
        {
            assets.finalize();
            states.push(FlappyStates::makePlay(context()));
        }

        FlappyContext context()
        {
            return FlappyContext{EngineServices{input, assets, states, clock, resources},
                                 config, tuning, random, events, score, FontHandle{}};
        }

        // One frame: the keys pressed this frame, one fixed step, then the
        // end-of-frame bus dispatch (FlappyGame::onFrameEnd).
        void frame(std::vector<Key> pressed = {})
        {
            input.beginFrame();
            for (Key key : pressed)
            {
                input.handleEvent(WindowEvent::KeyPressed{key});
                input.handleEvent(WindowEvent::KeyReleased{key});
            }
            FrameTime ft;
            ft.dt = 1.0 / 120.0;
            ft.fixedDt = 1.0 / 120.0;
            ft.fixedSteps = 1;
            states.update(ft);
            events.dispatch();
        }

        template <class S>
        S *top() { return dynamic_cast<S *>(states.top()); }

        PlayState &play()
        {
            // The bottom state: top() is it only when no overlay is up.
            PlayState *found = states.findFirst([](IGameState *s) { return dynamic_cast<PlayState *>(s); });
            REQUIRE(found != nullptr);
            return *found;
        }

        FlappyConfig config;
        FlappyTuning tuning;
        Random random{3};
        EventBus events;
        FakeStore store;
        ScoreService score{store};

        AssetDatabase assets;
        ResourceCache resources;
        InputManager input;
        GameClock clock{120.0};
        StateMachine<IGameState> states;
    };
}

TEST_SUITE("Flappy states")
{
    TEST_CASE("the game opens on Ready over Play, and the world waits")
    {
        Harness h;
        h.frame();
        REQUIRE(h.top<ReadyState>() != nullptr);
        const float y = h.play().session().registry().get<PositionComponent>(h.play().session().bird())->y;
        for (int i = 0; i < 30; ++i)
            h.frame();
        CHECK(h.play().session().registry().get<PositionComponent>(h.play().session().bird())->y == y);
    }

    TEST_CASE("a flap on Ready starts the round with that flap")
    {
        Harness h;
        h.frame();
        const auto &session = h.play().session();
        const float y = session.registry().get<PositionComponent>(session.bird())->y;

        h.frame({Key::Space}); // Ready pops, Play is told to start
        CHECK(h.top<PlayState>() != nullptr);
        h.frame(); // Play ticks with the pending flap
        CHECK(session.registry().get<PositionComponent>(session.bird())->y < y);
    }

    TEST_CASE("Escape pauses and resumes and the world is frozen while paused")
    {
        Harness h;
        h.frame();
        h.frame({Key::Space});
        h.frame();

        h.frame({Key::Escape});
        REQUIRE(h.top<PauseState>() != nullptr);
        const auto &session = h.play().session();
        const float y = session.registry().get<PositionComponent>(session.bird())->y;
        for (int i = 0; i < 30; ++i)
            h.frame();
        CHECK(session.registry().get<PositionComponent>(session.bird())->y == y);

        h.frame({Key::Escape});
        CHECK(h.top<PlayState>() != nullptr);
    }

    TEST_CASE("a crash shows Game over and after the delay Space restarts on Ready with a fresh round")
    {
        Harness h;
        h.frame();
        h.frame({Key::Space});
        for (int i = 0; i < 1000 && !h.top<GameOverState>(); ++i)
            h.frame();
        REQUIRE(h.top<GameOverState>() != nullptr);
        CHECK(h.play().session().isOver());
        CHECK_FALSE(h.score.running());

        // Ignored during the input delay.
        h.frame({Key::Space});
        CHECK(h.top<GameOverState>() != nullptr);

        for (int i = 0; i < static_cast<int>(GameOverState::kInputDelay * 120.0) + 1; ++i)
            h.frame();
        h.frame({Key::Space});
        CHECK(h.top<ReadyState>() != nullptr);
        CHECK_FALSE(h.play().session().isOver());
        CHECK(h.score.running());
    }

    TEST_CASE("Escape on Ready quits")
    {
        Harness h;
        h.frame();
        h.frame({Key::Escape});
        CHECK(h.input.shouldQuit());
    }
}

} // namespace flappy
