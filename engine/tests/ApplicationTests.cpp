// Tests for Application (engine/core/Application.h, restructure R15): the main
// loop on a headless backend (support/HeadlessRenderer.h). One frame per
// present, window events before the states update, the state stack drained
// top to bottom before IGame::onShutdown, and the factory's contract.
#include <doctest/doctest.h>

#include <memory>
#include <string>
#include <vector>

#include "HeadlessRenderer.h"
#include "engine/core/Application.h"
#include "engine/core/IGame.h"
#include "engine/render/RenderSystem.h"
#include "engine/state/IGameState.h"
#include "engine/state/StateMachine.h"
#include "engine/utility/EngineExceptions.h"

namespace engine
{
namespace
{
    // Logs its hooks as "<name>.<hook>". Draws one rect each frame. On its first
    // update it may push `child` (applied at the end of that update).
    class LoggingState : public IGameState
    {
    public:
        LoggingState(std::string name, std::vector<std::string> &log, StateMachine<IGameState> &states,
                     std::unique_ptr<IGameState> child = nullptr)
            : name_(std::move(name)), log_(log), states_(states), child_(std::move(child)) {}

        void onEnter() override { log_.push_back(name_ + ".onEnter"); }
        void onExit() override { log_.push_back(name_ + ".onExit"); }
        void update(const FrameTime &) override
        {
            log_.push_back(name_ + ".update");
            if (child_)
                states_.push(std::move(child_));
        }
        void render(RenderSystem &renderSystem, const FrameTime &) override
        {
            renderSystem.submitRect(RenderLayer::UI, 0.f, 0.f, 0.f, 1.f, 1.f, Color::White);
        }

    private:
        std::string name_;
        std::vector<std::string> &log_;     // the test's; outlives the Application
        StateMachine<IGameState> &states_;  // Application's, which owns this state
        std::unique_ptr<IGameState> child_;
    };

    // Starts with "a"; with `withChild`, "a" pushes "b" on its first update.
    class LoggingGame : public IGame
    {
    public:
        LoggingGame(std::vector<std::string> &log, bool withChild) : log_(log), withChild_(withChild) {}

        EngineConfig config() const override
        {
            EngineConfig engineConfig;
            engineConfig.windowWidth = 320;
            engineConfig.windowHeight = 200;
            return engineConfig;
        }
        void registerAssets(AssetDatabase &) override {}
        std::unique_ptr<IGameState> createInitialState(EngineServices engine) override
        {
            std::unique_ptr<IGameState> child =
                withChild_ ? std::make_unique<LoggingState>("b", log_, engine.states) : nullptr;
            return std::make_unique<LoggingState>("a", log_, engine.states, std::move(child));
        }
        void onFrameEnd(const FrameTime &) override { log_.push_back("game.onFrameEnd"); }
        void onShutdown() override { log_.push_back("game.onShutdown"); }

    private:
        std::vector<std::string> &log_; // the test's; outlives the Application
        bool withChild_;
    };

    int count(const std::vector<std::string> &log, const std::string &entry)
    {
        int n = 0;
        for (const std::string &line : log)
            n += line == entry ? 1 : 0;
        return n;
    }
}

TEST_SUITE("Application")
{
    TEST_CASE("run draws one frame per loop until the backend closes, then exits the states top to bottom")
    {
        std::vector<std::string> log;
        HeadlessRun run;
        run.frames = 3;
        {
            Application app(std::make_unique<LoggingGame>(log, true), headless(run));
            CHECK(app.run() == 0);
        }

        CHECK(run.presented == 3);
        CHECK(run.viewport == Vec2f{320.f, 200.f}); // the factory got the game's config
        // Pushes apply at the end of an update: "a" enters in the first frame and
        // updates in the second, where it pushes "b", which renders over it from
        // then on and blocks its updates.
        CHECK(run.rects == std::vector<int>{1, 2, 2});
        CHECK(count(log, "a.update") == 1);
        CHECK(count(log, "b.update") == 1);
        CHECK(count(log, "game.onFrameEnd") == 3);
        const std::vector<std::string> tail(log.end() - 3, log.end());
        CHECK(tail == std::vector<std::string>{"b.onExit", "a.onExit", "game.onShutdown"});
    }

    TEST_CASE("a Closed event ends the loop before the states update that frame")
    {
        std::vector<std::string> log;
        HeadlessRun run;
        run.frames = 10;
        run.events[2] = {WindowEvent{WindowEvent::Closed{}}};
        {
            Application app(std::make_unique<LoggingGame>(log, false), headless(run));
            CHECK(app.run() == 0);
        }

        CHECK(run.presented == 2);
        CHECK(log == std::vector<std::string>{"a.onEnter", "game.onFrameEnd", "a.update", "game.onFrameEnd",
                                              "a.onExit", "game.onShutdown"});
    }

    TEST_CASE("the window events of a frame reach the input before the states update")
    {
        std::vector<std::string> log;
        HeadlessRun run;
        run.frames = 2;
        run.events[0] = {WindowEvent{WindowEvent::Resized{Vec2u{640, 400}}}};

        // The input is Application's; a state reads it through EngineServices.
        class SizeGame : public LoggingGame
        {
        public:
            SizeGame(std::vector<std::string> &log, Vec2u &seen) : LoggingGame(log, false), seen_(seen) {}
            std::unique_ptr<IGameState> createInitialState(EngineServices engine) override
            {
                input_ = &engine.input;
                return LoggingGame::createInitialState(engine);
            }
            void onFrameEnd(const FrameTime &) override
            {
                if (input_)
                    seen_ = input_->windowSize();
            }

        private:
            Vec2u &seen_;
            const InputManager *input_ = nullptr; // Application's
        };

        Vec2u seen{0, 0};
        {
            Application app(std::make_unique<SizeGame>(log, seen), headless(run));
            CHECK(app.run() == 0);
        }
        CHECK(seen == Vec2u{640, 400});
    }

    TEST_CASE("a factory that makes no backend is a startup error")
    {
        std::vector<std::string> log;
        const RendererFactory none = [](const EngineConfig &, ResourceCache &) { return std::unique_ptr<IRenderer>{}; };
        CHECK_THROWS_AS(Application(std::make_unique<LoggingGame>(log, false), none), EngineException);
        CHECK(log.empty()); // no state was made
    }
}

} // namespace engine
