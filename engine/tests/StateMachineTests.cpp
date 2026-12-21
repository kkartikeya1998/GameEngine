// Characterization tests for StateMachine (engine/state/StateMachine.h).
//
// render() needs a real RenderSystem. It is built over a recording fake
// IRenderer, so these tests open no window.
#include <doctest/doctest.h>

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "engine/render/IRenderer.h"
#include "engine/assets/FileSystemAssetResolver.h"
#include "engine/render/RenderSystem.h"
#include "engine/resources/ResourceCache.h"
#include "engine/state/IGameState.h"
#include "engine/state/StateMachine.h"

namespace engine
{
namespace
{
    using Log = std::vector<std::string>;

    class FakeState : public IGameState
    {
    public:
        FakeState(std::string name, Log &log, bool blocksUpdate = true, bool blocksRender = false)
            : name_(std::move(name)), log_(log), blocksUpdate_(blocksUpdate), blocksRender_(blocksRender) {}

        ~FakeState() override
        {
            if (onDestroyHook)
                onDestroyHook();
        }

        void onEnter() override
        {
            log_.push_back(name_ + ":enter");
            if (onEnterHook)
                onEnterHook();
        }
        void onExit() override
        {
            log_.push_back(name_ + ":exit");
            if (onExitHook)
                onExitHook();
        }
        void update(const FrameTime &frameTime) override
        {
            lastUpdate = &frameTime;
            log_.push_back(name_ + ":update");
            if (onUpdateHook)
                onUpdateHook();
        }
        void updateBlocked(const FrameTime &, bool stilled) override
        {
            ++blockedUpdates;
            lastStilled = stilled;
        }
        void render(RenderSystem &, const FrameTime &frameTime) override
        {
            lastRender = &frameTime;
            log_.push_back(name_ + ":render");
        }

        bool blocksUpdateBelow() const override { return blocksUpdate_; }
        bool blocksRenderBelow() const override { return blocksRender_; }
        bool stillsBelow() const override
        {
            ++stillsAsked;
            return stills;
        }

        const std::string &name() const { return name_; }

        std::function<void()> onUpdateHook;
        std::function<void()> onEnterHook;
        std::function<void()> onExitHook;
        std::function<void()> onDestroyHook;
        bool stills = false; // the answer of stillsBelow
        int blockedUpdates = 0; // not in the log, as the next two
        std::optional<bool> lastStilled; // given to the last updateBlocked
        mutable int stillsAsked = 0;
        const FrameTime *lastUpdate = nullptr; // only compared by address, never read after the call
        const FrameTime *lastRender = nullptr;

    private:
        std::string name_;
        Log &log_; // the test's log outlives every state in it
        bool blocksUpdate_;
        bool blocksRender_;
    };

    std::unique_ptr<FakeState> makeState(std::string name, Log &log, bool blocksUpdate = true, bool blocksRender = false)
    {
        return std::make_unique<FakeState>(std::move(name), log, blocksUpdate, blocksRender);
    }

    std::string topName(const StateMachine<IGameState> &machine)
    {
        auto *top = dynamic_cast<FakeState *>(machine.top());
        return top ? top->name() : std::string{};
    }

    class RecordingRenderer : public IRenderer
    {
    public:
        explicit RecordingRenderer(Log &log) : log_(log) {}

        void clear() override { log_.push_back("renderer:clear"); }
        void beginWorldView(const CameraView &) override {}
        void setDefaultView() override {}
        void drawSprite(const SpriteDraw &) override {}
        void drawDebugRect(float, float, float, float) override {}
        void drawRect(float, float, float, float, Color, bool) override {}
        void drawRing(const RingDraw &) override {}
        void drawText(const ResolvedText &) override {}
        Vec2f viewportSize() const override { return {16.f, 16.f}; }
        void present() override { log_.push_back("renderer:present"); }
        bool isOpen() const override { return true; }
        std::optional<WindowEvent> pollEvent() override { return std::nullopt; }

    private:
        Log &log_; // the test's log outlives the RenderSystem that owns this
    };

    // A RenderSystem over RecordingRenderer.
    struct RenderFixture
    {
        explicit RenderFixture(Log &log)
            : renderSystem(std::make_unique<RecordingRenderer>(log), resources, 16)
        {
        }

        FileSystemAssetResolver resolver{""};
        ResourceCache resources{resolver};
        RenderSystem renderSystem;
    };
}

TEST_SUITE("StateMachine")
{
    TEST_CASE("updateBlocked reaches every state below the blocking one instead of update, and no other")
    {
        Log log;
        StateMachine<IGameState> machine;
        auto bottom = makeState("bottom", log);
        auto middle = makeState("middle", log);
        auto through = makeState("through", log, false);
        FakeState *const states[] = {bottom.get(), middle.get(), through.get()};
        machine.push(std::move(bottom));
        machine.push(std::move(middle));
        machine.push(std::move(through)); // lets the middle one update
        machine.update(FrameTime{});      // applies the pushes
        log.clear();
        machine.update(FrameTime{});
        CHECK(log == Log{"through:update", "middle:update"});
        CHECK(states[0]->blockedUpdates == 1);
        CHECK(states[1]->blockedUpdates == 0);
        CHECK(states[2]->blockedUpdates == 0);
    }

    TEST_CASE("updateBlocked gets stillsBelow of the state that blocks, in every state below it, and of no other (D199)")
    {
        Log log;
        StateMachine<IGameState> machine;
        auto bottom = makeState("bottom", log);
        auto middle = makeState("middle", log);
        auto blocking = makeState("blocking", log);
        auto through = makeState("through", log, false);
        FakeState *const states[] = {bottom.get(), middle.get(), blocking.get(), through.get()};
        SUBCASE("it stills") { blocking->stills = true; }
        SUBCASE("it doesn't; one above it that lets updates through would, and so would one below")
        {
            through->stills = true;
            middle->stills = true;
        }
        const bool stilled = blocking->stills;
        machine.push(std::move(bottom));
        machine.push(std::move(middle));
        machine.push(std::move(blocking));
        machine.push(std::move(through));
        machine.update(FrameTime{}); // applies the pushes
        machine.update(FrameTime{});
        CHECK(states[0]->lastStilled == stilled);
        CHECK(states[1]->lastStilled == stilled);
        CHECK_FALSE(states[2]->lastStilled.has_value()); // it was updated
        CHECK_FALSE(states[3]->lastStilled.has_value());
        CHECK(states[1]->stillsAsked == 0);
        CHECK(states[3]->stillsAsked == 0);
    }

    TEST_CASE("a new machine is empty")
    {
        StateMachine<IGameState> machine;
        CHECK(machine.empty());
        CHECK(machine.top() == nullptr);
    }

    TEST_CASE("push is deferred until the end of update, and the pushed state is not updated that frame")
    {
        Log log;
        StateMachine<IGameState> machine;
        machine.push(makeState("A", log));

        CHECK(machine.empty());
        CHECK(log.empty());

        machine.update(FrameTime{});
        CHECK(topName(machine) == "A");
        CHECK(log == Log{"A:enter"});

        machine.update(FrameTime{});
        CHECK(log == Log{"A:enter", "A:update"});
    }

    TEST_CASE("pop is deferred: the top state updates, then exits at the end of update")
    {
        Log log;
        StateMachine<IGameState> machine;
        machine.push(makeState("A", log));
        machine.push(makeState("B", log));
        machine.update(FrameTime{});
        log.clear();

        machine.pop();
        CHECK(topName(machine) == "B");

        machine.update(FrameTime{});
        CHECK(log == Log{"B:update", "B:exit"});
        CHECK(topName(machine) == "A");
    }

    TEST_CASE("replace exits the top state, then enters the new one")
    {
        Log log;
        StateMachine<IGameState> machine;
        machine.push(makeState("A", log));
        machine.update(FrameTime{});
        log.clear();

        machine.replace(makeState("B", log));
        machine.update(FrameTime{});

        CHECK(log == Log{"A:update", "A:exit", "B:enter"});
        CHECK(topName(machine) == "B");

        machine.pop();
        machine.update(FrameTime{});
        CHECK(machine.empty());
    }

    TEST_CASE("replace on an empty machine just pushes")
    {
        Log log;
        StateMachine<IGameState> machine;
        machine.replace(makeState("A", log));
        machine.update(FrameTime{});

        CHECK(log == Log{"A:enter"});
        CHECK(topName(machine) == "A");
    }

    TEST_CASE("pop on an empty machine is a no-op")
    {
        StateMachine<IGameState> machine;
        machine.pop();
        machine.update(FrameTime{});
        CHECK(machine.empty());
    }

    TEST_CASE("several pending operations apply in the order they were queued")
    {
        Log log;
        StateMachine<IGameState> machine;
        machine.push(makeState("A", log));
        machine.push(makeState("B", log));
        machine.pop();
        machine.push(makeState("C", log));
        machine.update(FrameTime{});

        CHECK(log == Log{"A:enter", "B:enter", "B:exit", "C:enter"});
        CHECK(topName(machine) == "C");
    }

    TEST_CASE("remove is deferred, and takes the top state off with its onExit")
    {
        Log log;
        StateMachine<IGameState> machine;
        auto b = makeState("B", log);
        b->onDestroyHook = [&] { log.push_back("B:destroy"); };
        const IGameState *const target = b.get();
        machine.push(makeState("A", log));
        machine.push(std::move(b));
        machine.update(FrameTime{});
        log.clear();

        machine.remove(target);
        CHECK(topName(machine) == "B");

        machine.update(FrameTime{});
        CHECK(log == Log{"B:update", "B:exit", "B:destroy"});
        CHECK(topName(machine) == "A");
    }

    TEST_CASE("remove takes a state out of the middle - the ones above and below stay and aren't told")
    {
        Log log;
        StateMachine<IGameState> machine;
        auto b = makeState("B", log, /*blocksUpdate=*/false);
        const IGameState *const target = b.get();
        bool sawNull = false;
        b->onDestroyHook = [&]
        {
            log.push_back("B:destroy");
            machine.findFirst([&](IGameState *state) { sawNull |= state == nullptr; return false; });
        };
        machine.push(makeState("A", log, false));
        machine.push(std::move(b));
        machine.push(makeState("C", log, false));
        machine.update(FrameTime{});
        log.clear();

        machine.remove(target);
        machine.update(FrameTime{});
        CHECK(log == Log{"C:update", "B:update", "A:update", "B:exit", "B:destroy"});
        CHECK_FALSE(sawNull);
        log.clear();

        machine.update(FrameTime{});
        CHECK(log == Log{"C:update", "A:update"});
    }

    TEST_CASE("remove of a state that isn't in the stack, or of null, does nothing")
    {
        Log log;
        StateMachine<IGameState> machine;
        const auto stranger = makeState("stranger", log);
        machine.remove(stranger.get()); // on an empty stack
        machine.push(makeState("A", log));
        machine.update(FrameTime{});

        machine.remove(stranger.get());
        machine.remove(nullptr);
        machine.update(FrameTime{});

        CHECK(log == Log{"A:enter", "A:update"});
        CHECK(topName(machine) == "A");
    }

    TEST_CASE("a state removed twice exits once")
    {
        Log log;
        StateMachine<IGameState> machine;
        auto b = makeState("B", log);
        const IGameState *const target = b.get();
        machine.push(makeState("A", log));
        machine.push(std::move(b));
        machine.update(FrameTime{});
        log.clear();

        machine.remove(target);
        machine.remove(target);
        machine.update(FrameTime{});

        CHECK(log == Log{"B:update", "B:exit"});
        CHECK(topName(machine) == "A");
    }

    TEST_CASE("remove applies in the order it was queued, and leaves what was pushed around it")
    {
        Log log;
        StateMachine<IGameState> machine;
        auto a = makeState("A", log);
        const IGameState *const target = a.get();

        SUBCASE("push A, push B, remove A")
        {
            machine.push(std::move(a));
            machine.push(makeState("B", log));
            machine.remove(target);
            machine.update(FrameTime{});
            CHECK(log == Log{"A:enter", "B:enter", "A:exit"});
        }

        SUBCASE("remove A, push B")
        {
            machine.push(std::move(a));
            machine.update(FrameTime{});
            log.clear();

            machine.remove(target);
            machine.push(makeState("B", log));
            machine.update(FrameTime{});
            CHECK(log == Log{"A:update", "A:exit", "B:enter"});
        }

        CHECK(topName(machine) == "B");
        machine.pop();
        machine.update(FrameTime{});
        CHECK(machine.empty()); // only B was left
    }

    TEST_CASE("a remove queued from onExit is handled in the same update")
    {
        Log log;
        StateMachine<IGameState> machine;
        auto a = makeState("A", log);
        const IGameState *const target = a.get();
        auto b = makeState("B", log);
        b->onExitHook = [&] { machine.remove(target); };
        machine.push(makeState("base", log));
        machine.push(std::move(a));
        machine.push(std::move(b));
        machine.update(FrameTime{});
        log.clear();

        machine.pop();
        machine.update(FrameTime{});

        CHECK(log == Log{"B:update", "B:exit", "A:exit"});
        CHECK(topName(machine) == "base");
    }

    TEST_CASE("clear drops a queued remove: the state exits once")
    {
        Log log;
        StateMachine<IGameState> machine;
        auto a = makeState("A", log);
        const IGameState *const target = a.get();
        machine.push(std::move(a));
        machine.update(FrameTime{});

        machine.remove(target);
        machine.clear();
        machine.update(FrameTime{});

        CHECK(log == Log{"A:enter", "A:exit"});
        CHECK(machine.empty());
    }

    TEST_CASE("replace of a given state: the old one exits and is destroyed, then the new one enters in its place (D199)")
    {
        Log log;
        StateMachine<IGameState> machine;
        auto old = makeState("old", log, /*blocksUpdate=*/false);
        const IGameState *const target = old.get();
        bool sawNull = false;
        old->onDestroyHook = [&]
        {
            log.push_back("old:destroy");
            machine.findFirst([&](IGameState *state) { sawNull |= state == nullptr; return false; });
        };
        machine.push(makeState("bottom", log, false));
        machine.push(std::move(old));

        SUBCASE("at the top")
        {
            machine.update(FrameTime{});
            log.clear();
            machine.replace(target, makeState("new", log, false));
            CHECK(topName(machine) == "old"); // deferred
            machine.update(FrameTime{});
            CHECK(log == Log{"old:update", "bottom:update", "old:exit", "old:destroy", "new:enter"});
            log.clear();
            machine.update(FrameTime{});
            CHECK(log == Log{"new:update", "bottom:update"});
        }
        SUBCASE("in the middle: the ones above and below stay and aren't told")
        {
            machine.push(makeState("above", log, false));
            machine.update(FrameTime{});
            log.clear();
            machine.replace(target, makeState("new", log, false));
            machine.update(FrameTime{});
            CHECK(log == Log{"above:update", "old:update", "bottom:update", "old:exit", "old:destroy", "new:enter"});
            log.clear();
            machine.update(FrameTime{});
            CHECK(log == Log{"above:update", "new:update", "bottom:update"});
        }
        SUBCASE("under one that was pushed before it in the same update")
        {
            machine.update(FrameTime{});
            log.clear();
            machine.push(makeState("above", log, false));
            machine.replace(target, makeState("new", log, false));
            machine.update(FrameTime{});
            CHECK(log == Log{"old:update", "bottom:update", "above:enter", "old:exit", "old:destroy", "new:enter"});
            log.clear();
            machine.update(FrameTime{});
            CHECK(log == Log{"above:update", "new:update", "bottom:update"});
        }
        CHECK_FALSE(sawNull);
    }

    TEST_CASE("replace of a state that isn't in the stack drops the new one, which is never entered")
    {
        Log log;
        StateMachine<IGameState> machine;
        const auto stranger = makeState("stranger", log);
        machine.push(makeState("A", log));
        machine.update(FrameTime{});
        log.clear();

        auto dropped = makeState("new", log);
        dropped->onDestroyHook = [&] { log.push_back("new:destroy"); };
        const IGameState *which = nullptr;
        SUBCASE("a stranger") { which = stranger.get(); }
        SUBCASE("null") {}
        machine.replace(which, std::move(dropped));
        machine.update(FrameTime{});

        CHECK(log == Log{"A:update", "new:destroy"});
        CHECK(topName(machine) == "A");
    }

    TEST_CASE("a state that replaced another can be replaced in the same update")
    {
        Log log;
        StateMachine<IGameState> machine;
        auto first = makeState("first", log);
        auto second = makeState("second", log);
        const IGameState *const firstPtr = first.get();
        const IGameState *const secondPtr = second.get();
        machine.push(std::move(first));
        machine.update(FrameTime{});
        log.clear();

        machine.replace(firstPtr, std::move(second));
        machine.replace(secondPtr, makeState("third", log));
        machine.update(FrameTime{});

        CHECK(log == Log{"first:update", "first:exit", "second:enter", "second:exit", "third:enter"});
        CHECK(topName(machine) == "third");
        machine.pop();
        machine.update(FrameTime{});
        CHECK(machine.empty());
    }

    TEST_CASE("clear drops a queued replace of a given state: the old one exits once, the new one is never entered")
    {
        Log log;
        StateMachine<IGameState> machine;
        auto old = makeState("old", log);
        const IGameState *const target = old.get();
        machine.push(std::move(old));
        machine.update(FrameTime{});

        machine.replace(target, makeState("new", log));
        machine.clear();
        machine.update(FrameTime{});

        CHECK(log == Log{"old:enter", "old:exit"});
        CHECK(machine.empty());
    }

    TEST_CASE("update runs top-down and stops at the first state that blocks updates below")
    {
        Log log;
        StateMachine<IGameState> machine;
        machine.push(makeState("bottom", log, /*blocksUpdate=*/false));
        machine.push(makeState("middle", log, /*blocksUpdate=*/true));
        machine.push(makeState("top", log, /*blocksUpdate=*/false));
        machine.update(FrameTime{});
        log.clear();

        machine.update(FrameTime{});
        CHECK(log == Log{"top:update", "middle:update"});
    }

    TEST_CASE("with no blocking states every state updates, top first")
    {
        Log log;
        StateMachine<IGameState> machine;
        machine.push(makeState("bottom", log, false));
        machine.push(makeState("top", log, false));
        machine.update(FrameTime{});
        log.clear();

        machine.update(FrameTime{});
        CHECK(log == Log{"top:update", "bottom:update"});
    }

    TEST_CASE("an operation queued from inside a state's update applies after every state has updated")
    {
        Log log;
        StateMachine<IGameState> machine;
        machine.push(makeState("bottom", log, false));
        auto top = makeState("top", log, false);
        FakeState *topRaw = top.get();
        machine.push(std::move(top));
        machine.update(FrameTime{});
        log.clear();

        topRaw->onUpdateHook = [&]
        {
            machine.push(makeState("overlay", log));
            topRaw->onUpdateHook = nullptr;
        };
        machine.update(FrameTime{});

        CHECK(log == Log{"top:update", "bottom:update", "overlay:enter"});
        CHECK(topName(machine) == "overlay");
    }

    TEST_CASE("findFirst searches from the top and returns the first non-empty result")
    {
        Log log;
        StateMachine<IGameState> machine;
        machine.push(makeState("A", log));
        machine.push(makeState("B", log));
        machine.push(makeState("A", log));
        machine.update(FrameTime{});

        auto *found = machine.findFirst([](IGameState *s) -> FakeState *
                                        {
            auto *f = dynamic_cast<FakeState *>(s);
            return (f && f->name() == "A") ? f : nullptr; });
        CHECK(found == machine.top());

        auto *missing = machine.findFirst([](IGameState *s) -> FakeState *
                                          {
            auto *f = dynamic_cast<FakeState *>(s);
            return (f && f->name() == "Z") ? f : nullptr; });
        CHECK(missing == nullptr);
    }

    TEST_CASE("render draws bottom-up inside one beginFrame/endFrame")
    {
        Log log;
        RenderFixture fixture(log);
        StateMachine<IGameState> machine;
        machine.push(makeState("bottom", log));
        machine.push(makeState("top", log));
        machine.update(FrameTime{});
        log.clear();

        machine.render(fixture.renderSystem, FrameTime{});

        CHECK(log == Log{"bottom:render", "top:render", "renderer:clear", "renderer:present"});
    }

    TEST_CASE("render skips states below the topmost state that blocks render")
    {
        Log log;
        RenderFixture fixture(log);
        StateMachine<IGameState> machine;
        machine.push(makeState("bottom", log));
        machine.push(makeState("middle", log, true, /*blocksRender=*/true));
        machine.push(makeState("top", log));
        machine.update(FrameTime{});
        log.clear();

        machine.render(fixture.renderSystem, FrameTime{});

        CHECK(log == Log{"middle:render", "top:render", "renderer:clear", "renderer:present"});
    }

    TEST_CASE("render on an empty machine still clears and presents")
    {
        Log log;
        RenderFixture fixture(log);
        StateMachine<IGameState> machine;

        machine.render(fixture.renderSystem, FrameTime{});

        CHECK(log == Log{"renderer:clear", "renderer:present"});
    }

    TEST_CASE("update and render hand every visited state the caller's FrameTime")
    {
        Log log;
        RenderFixture fixture(log);
        StateMachine<IGameState> machine;
        auto bottom = makeState("bottom", log, /*blocksUpdate=*/false);
        auto top = makeState("top", log, /*blocksUpdate=*/false);
        FakeState *bottomPtr = bottom.get();
        FakeState *topPtr = top.get();
        machine.push(std::move(bottom));
        machine.push(std::move(top));
        machine.update(FrameTime{});

        FrameTime frameTime{};
        frameTime.dt = 0.02;
        frameTime.fixedSteps = 1;
        machine.update(frameTime);
        machine.render(fixture.renderSystem, frameTime);

        CHECK(bottomPtr->lastUpdate == &frameTime);
        CHECK(topPtr->lastUpdate == &frameTime);
        CHECK(bottomPtr->lastRender == &frameTime);
        CHECK(topPtr->lastRender == &frameTime);
    }

    TEST_CASE("clear calls onExit from the top down and destroys each state after its onExit")
    {
        Log log;
        StateMachine<IGameState> machine;
        for (const char *name : {"bottom", "middle", "top"})
        {
            auto state = makeState(name, log);
            const std::string tag = std::string(name) + ":destroyed";
            state->onDestroyHook = [&log, tag] { log.push_back(tag); };
            machine.push(std::move(state));
        }
        machine.update(FrameTime{});
        log.clear();

        machine.clear();

        CHECK(machine.empty());
        CHECK(machine.top() == nullptr);
        CHECK(log == Log{"top:exit", "top:destroyed", "middle:exit", "middle:destroyed",
                         "bottom:exit", "bottom:destroyed"});
    }

    TEST_CASE("clear discards queued states without entering or exiting them")
    {
        Log log;
        StateMachine<IGameState> machine;
        machine.push(makeState("A", log));
        machine.update(FrameTime{});
        auto queued = makeState("queued", log);
        bool queuedDestroyed = false;
        queued->onDestroyHook = [&] { queuedDestroyed = true; };
        machine.push(std::move(queued));
        log.clear();

        machine.clear();

        CHECK(log == Log{"A:exit"});
        CHECK(queuedDestroyed);
        machine.update(FrameTime{});
        CHECK(machine.empty());
    }

    TEST_CASE("an operation queued from onExit during clear is dropped")
    {
        Log log;
        StateMachine<IGameState> machine;
        auto state = makeState("A", log);
        state->onExitHook = [&] { machine.push(makeState("late", log)); };
        machine.push(std::move(state));
        machine.update(FrameTime{});

        machine.clear();
        machine.update(FrameTime{});

        CHECK(machine.empty());
        CHECK(log == Log{"A:enter", "A:exit"});
    }

    TEST_CASE("clear on an empty machine is a no-op")
    {
        StateMachine<IGameState> machine;
        machine.clear();
        CHECK(machine.empty());
    }

    TEST_CASE("a state that pushes from onEnter: the pushed state is entered in the same update")
    {
        Log log;
        StateMachine<IGameState> machine;
        auto first = makeState("A", log);
        first->onEnterHook = [&] { machine.push(makeState("B", log)); };
        machine.push(std::move(first));
        // More queued operations after the push, so the queue would grow while applied.
        machine.push(makeState("C", log));

        machine.update(FrameTime{});

        CHECK(log == Log{"A:enter", "C:enter", "B:enter"});
        CHECK(topName(machine) == "B");
    }

    TEST_CASE("a state that pops itself from onEnter is exited in the same update")
    {
        Log log;
        StateMachine<IGameState> machine;
        machine.push(makeState("base", log));
        auto transient = makeState("transient", log);
        transient->onEnterHook = [&] { machine.pop(); };
        machine.push(std::move(transient));

        machine.update(FrameTime{});

        CHECK(log == Log{"base:enter", "transient:enter", "transient:exit"});
        CHECK(topName(machine) == "base");
    }

    TEST_CASE("a state that pushes from onExit during a pop is handled in the same update")
    {
        Log log;
        StateMachine<IGameState> machine;
        machine.push(makeState("base", log));
        auto overlay = makeState("overlay", log);
        overlay->onExitHook = [&] { machine.push(makeState("next", log)); };
        machine.push(std::move(overlay));
        machine.update(FrameTime{});
        log.clear();

        machine.pop();
        machine.update(FrameTime{});

        CHECK(log == Log{"overlay:update", "overlay:exit", "next:enter"});
        CHECK(topName(machine) == "next");
    }

    TEST_CASE("endless pushes from onEnter stop after kMaxPendingRounds rounds and resume next update")
    {
        Log log;
        StateMachine<IGameState> machine;
        int entered = 0;
        std::function<std::unique_ptr<FakeState>()> makeChain = [&]
        {
            auto state = makeState("chain", log, /*blocksUpdate=*/true);
            state->onEnterHook = [&] { ++entered; machine.push(makeChain()); };
            return state;
        };
        machine.push(makeChain());

        machine.update(FrameTime{});
        CHECK(entered == StateMachine<IGameState>::kMaxPendingRounds);

        machine.update(FrameTime{});
        CHECK(entered == 2 * StateMachine<IGameState>::kMaxPendingRounds);

        machine.clear(); // drops the still-queued state; stops the chain
        CHECK(machine.empty());
    }
}

} // namespace engine
