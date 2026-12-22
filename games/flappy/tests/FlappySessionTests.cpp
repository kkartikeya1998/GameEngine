// FlappySession (flappy/session): the system order, a seeded round, the score
// flowing through the EventBus, and reset.
#include <doctest/doctest.h>

#include <algorithm>
#include <string_view>
#include <vector>

#include "engine/ecs/components/PositionComponent.h"
#include "engine/events/EventBus.h"
#include "engine/utility/Random.h"
#include "flappy/content/FlappyTuning.h"
#include "flappy/domain/IBestScoreStore.h"
#include "flappy/domain/ScoreService.h"
#include "flappy/ecs/Components.h"
#include "flappy/session/FlappySession.h"

namespace flappy
{
using engine::EntityID;
using engine::EventBus;
using engine::FrameTime;
using engine::PositionComponent;
using engine::Random;
using engine::Stage;

namespace
{
    class FakeStore : public IBestScoreStore
    {
    public:
        int load() override { return 0; }
        void save(int best) override { saves.push_back(best); }
        std::vector<int> saves;
    };

    // One frame with one fixed step at 120 Hz.
    FrameTime step(int steps = 1)
    {
        FrameTime ft;
        ft.dt = 1.0 / 120.0;
        ft.fixedDt = 1.0 / 120.0;
        ft.fixedSteps = steps;
        return ft;
    }

    // The objects FlappyGame owns, in its order.
    struct World
    {
        explicit World(FlappyTuning t = {}) : tuning(t) {}
        FlappyTuning tuning;
        Random random{1};
        EventBus events;
        FakeStore store;
        ScoreService score{store};
    };
}

TEST_SUITE("FlappySession")
{
    TEST_CASE("the fixed-step order is the documented one, and nothing runs outside FixedUpdate")
    {
        World w;
        FlappySession session(w.tuning, Playfield{}, w.random, w.events, w.score);
        const std::vector<std::string_view> expected{"Flap",  "Gravity", "Scroll", "PipeSpawn", "VelocityIntegration",
                                                     "Score", "Crash",   "PipeCleanup"};
        CHECK(session.schedule().order(Stage::FixedUpdate) == expected);
        CHECK(session.schedule().size() == expected.size());
    }

    TEST_CASE("reset spawns the bird between ceiling and ground and starts a run")
    {
        World w;
        FlappySession session(w.tuning, Playfield{}, w.random, w.events, w.score);
        const auto *pos = session.registry().get<PositionComponent>(session.bird());
        REQUIRE(pos != nullptr);
        CHECK(pos->x == doctest::Approx(w.tuning.birdX));
        CHECK(pos->y < session.groundY());
        CHECK_FALSE(session.isOver());
        CHECK(w.score.running());
    }

    TEST_CASE("without flaps the bird falls to the ground and the run ends")
    {
        World w;
        FlappySession session(w.tuning, Playfield{}, w.random, w.events, w.score);
        for (int i = 0; i < 600 && !session.isOver(); ++i)
            session.tick(step(), false);
        REQUIRE(session.isOver());
        CHECK(session.registry().get<PositionComponent>(session.bird())->y >= session.groundY());
        w.events.dispatch();
        CHECK_FALSE(w.score.running());
    }

    TEST_CASE("a flap with no fixed step this frame acts in the next step")
    {
        World w;
        FlappySession session(w.tuning, Playfield{}, w.random, w.events, w.score);
        const float y0 = session.registry().get<PositionComponent>(session.bird())->y;
        session.tick(step(0), true);
        session.tick(step(1), false);
        CHECK(session.registry().get<PositionComponent>(session.bird())->y < y0);
    }

    TEST_CASE("a flap lifts the bird 84.8 px, and each step moves it once")
    {
        World w; // the shipped gravity and flapSpeed, at 120 steps/s
        FlappySession session(w.tuning, Playfield{}, w.random, w.events, w.score);
        const auto y = [&session] { return session.registry().get<PositionComponent>(session.bird())->y; };
        const float y0 = y();

        session.tick(step(), true);
        CHECK(y0 - y() == doctest::Approx(545.f / 120.f).epsilon(0.001)); // the average of 552.5 and 537.5

        float top = y();
        for (int i = 0; i < 60; ++i) // half a second: past the top, which is at 0.31 s
        {
            session.tick(step(), false);
            top = std::min(top, y());
        }
        REQUIRE_FALSE(session.isOver());
        CHECK(y0 - top == doctest::Approx(84.8f).epsilon(0.001));
        CHECK(y() > top);
    }

    TEST_CASE("passing a pipe scores one point once the bus is dispatched and reset starts over")
    {
        // Nearly no gravity and a gap taller than the bird's whole range of
        // y, so the bird flies straight through the first pair.
        FlappyTuning t;
        t.gravity = 0.001f;
        t.gapStart = 500.f;
        t.gapMin = 500.f;
        World w(t);
        FlappySession session(w.tuning, Playfield{}, w.random, w.events, w.score);

        // The first pair spawns at x = 520 and scrolls at speedStart; its
        // right edge (x + 40) passes the bird (x = 140) after 420 px.
        const int steps = static_cast<int>(420.f / t.speedStart * 120.f) + 10;
        for (int i = 0; i < steps; ++i)
            session.tick(step(), false);
        REQUIRE_FALSE(session.isOver());
        CHECK(w.score.score() == 0); // not dispatched yet
        w.events.dispatch();
        CHECK(w.score.score() == 1);

        session.reset();
        CHECK(w.score.score() == 0);
        CHECK(session.registry().collect<PipeComponent>().empty());
        CHECK_FALSE(session.isOver());
    }

    TEST_CASE("pipes that leave the screen are destroyed")
    {
        FlappyTuning t;
        t.gravity = 0.001f;
        t.gapStart = 500.f;
        t.gapMin = 500.f;
        World w(t);
        FlappySession session(w.tuning, Playfield{}, w.random, w.events, w.score);
        // 520 + 40 px to fully leave: ~3.2 s at 180 px/s; run 5 s.
        for (int i = 0; i < 600; ++i)
            session.tick(step(), false);
        for (EntityID id : session.registry().collect<PipeComponent, PositionComponent>())
            CHECK(session.registry().get<PositionComponent>(id)->x > -t.pipeWidth / 2.f);
    }
}

} // namespace flappy
