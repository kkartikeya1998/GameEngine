// Characterization tests for StateMachine (engine/state/StateMachine.h).
//
// Render() needs a real RenderSystem. It is built over a recording fake
// IRenderer and a 1x1 tile sheet written to the temp directory, so these
// tests don't touch /assets/.
#include <doctest/doctest.h>

#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include <SFML/Graphics/Image.hpp>

#include "engine/assets/metadata/RenderAssetMetadata.h"
#include "engine/assets/repositories/ComponentAssetRepository.h"
#include "engine/render/IRenderer.h"
#include "engine/render/RenderSystem.h"
#include "engine/state/IGameState.h"
#include "engine/state/StateMachine.h"

namespace
{
    using Log = std::vector<std::string>;

    class FakeState : public IGameState
    {
    public:
        FakeState(std::string name, Log &log, bool blocksUpdate = true, bool blocksRender = false)
            : name_(std::move(name)), log_(log), blocksUpdate_(blocksUpdate), blocksRender_(blocksRender) {}

        void OnEnter() override { log_.push_back(name_ + ":enter"); }
        void OnExit() override { log_.push_back(name_ + ":exit"); }
        void Update(const FrameTime &frameTime) override
        {
            lastUpdate = &frameTime;
            log_.push_back(name_ + ":update");
            if (onUpdate)
                onUpdate();
        }
        void Render(RenderSystem &, const FrameTime &frameTime) override
        {
            lastRender = &frameTime;
            log_.push_back(name_ + ":render");
        }

        bool BlocksUpdateBelow() const override { return blocksUpdate_; }
        bool BlocksRenderBelow() const override { return blocksRender_; }

        const std::string &name() const { return name_; }

        std::function<void()> onUpdate;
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
        auto *top = dynamic_cast<FakeState *>(machine.Top());
        return top ? top->name() : std::string{};
    }

    class RecordingRenderer : public IRenderer
    {
    public:
        explicit RecordingRenderer(Log &log) : log_(log) {}

        void clear() override { log_.push_back("renderer:clear"); }
        void beginWorldView(const CameraView &) override {}
        void setDefaultView() override {}
        void drawEntity(const ResolvedSprite &, RenderAnchor) override {}
        void drawDebugRect(float, float, float, float) override {}
        void drawRect(float, float, float, float, sf::Color, bool) override {}
        void drawText(const sf::Text &) override {}
        sf::Vector2f viewportSize() const override { return {16.f, 16.f}; }
        void present() override { log_.push_back("renderer:present"); }
        bool isOpen() const override { return true; }
        std::optional<sf::Event> pollEvent() override { return std::nullopt; }

    private:
        Log &log_; // the test's log outlives the RenderSystem that owns this
    };

    // A RenderSystem over RecordingRenderer, with a generated 1x1 tile sheet.
    struct RenderFixture
    {
        explicit RenderFixture(Log &log)
            : repository(nlohmann::json::object(), [](const std::string &id, const nlohmann::json &entry)
                         { return RenderAssetMetadata::fromJson(id, entry, 16); }),
              renderSystem(std::make_unique<RecordingRenderer>(log), repository, writeTileSheet(), 16)
        {
        }

        static std::filesystem::path writeTileSheet()
        {
            auto path = std::filesystem::temp_directory_path() / "engine_tests_tilesheet.png";
            sf::Image image(sf::Vector2u{1, 1}, sf::Color::White);
            REQUIRE(image.saveToFile(path));
            return path;
        }

        ComponentAssetRepository<RenderAssetMetadata> repository;
        RenderSystem renderSystem;
    };
}

TEST_SUITE("StateMachine")
{
    TEST_CASE("a new machine is empty")
    {
        StateMachine<IGameState> machine;
        CHECK(machine.Empty());
        CHECK(machine.Top() == nullptr);
    }

    TEST_CASE("Push is deferred until the end of Update, and the pushed state is not updated that frame")
    {
        Log log;
        StateMachine<IGameState> machine;
        machine.Push(makeState("A", log));

        CHECK(machine.Empty());
        CHECK(log.empty());

        machine.Update(FrameTime{});
        CHECK(topName(machine) == "A");
        CHECK(log == Log{"A:enter"});

        machine.Update(FrameTime{});
        CHECK(log == Log{"A:enter", "A:update"});
    }

    TEST_CASE("Pop is deferred: the top state updates, then exits at the end of Update")
    {
        Log log;
        StateMachine<IGameState> machine;
        machine.Push(makeState("A", log));
        machine.Push(makeState("B", log));
        machine.Update(FrameTime{});
        log.clear();

        machine.Pop();
        CHECK(topName(machine) == "B");

        machine.Update(FrameTime{});
        CHECK(log == Log{"B:update", "B:exit"});
        CHECK(topName(machine) == "A");
    }

    TEST_CASE("Replace exits the top state, then enters the new one")
    {
        Log log;
        StateMachine<IGameState> machine;
        machine.Push(makeState("A", log));
        machine.Update(FrameTime{});
        log.clear();

        machine.Replace(makeState("B", log));
        machine.Update(FrameTime{});

        CHECK(log == Log{"A:update", "A:exit", "B:enter"});
        CHECK(topName(machine) == "B");

        machine.Pop();
        machine.Update(FrameTime{});
        CHECK(machine.Empty());
    }

    TEST_CASE("Replace on an empty machine just pushes")
    {
        Log log;
        StateMachine<IGameState> machine;
        machine.Replace(makeState("A", log));
        machine.Update(FrameTime{});

        CHECK(log == Log{"A:enter"});
        CHECK(topName(machine) == "A");
    }

    TEST_CASE("Pop on an empty machine is a no-op")
    {
        StateMachine<IGameState> machine;
        machine.Pop();
        machine.Update(FrameTime{});
        CHECK(machine.Empty());
    }

    TEST_CASE("several pending operations apply in the order they were queued")
    {
        Log log;
        StateMachine<IGameState> machine;
        machine.Push(makeState("A", log));
        machine.Push(makeState("B", log));
        machine.Pop();
        machine.Push(makeState("C", log));
        machine.Update(FrameTime{});

        CHECK(log == Log{"A:enter", "B:enter", "B:exit", "C:enter"});
        CHECK(topName(machine) == "C");
    }

    TEST_CASE("Update runs top-down and stops at the first state that blocks updates below")
    {
        Log log;
        StateMachine<IGameState> machine;
        machine.Push(makeState("bottom", log, /*blocksUpdate=*/false));
        machine.Push(makeState("middle", log, /*blocksUpdate=*/true));
        machine.Push(makeState("top", log, /*blocksUpdate=*/false));
        machine.Update(FrameTime{});
        log.clear();

        machine.Update(FrameTime{});
        CHECK(log == Log{"top:update", "middle:update"});
    }

    TEST_CASE("with no blocking states every state updates, top first")
    {
        Log log;
        StateMachine<IGameState> machine;
        machine.Push(makeState("bottom", log, false));
        machine.Push(makeState("top", log, false));
        machine.Update(FrameTime{});
        log.clear();

        machine.Update(FrameTime{});
        CHECK(log == Log{"top:update", "bottom:update"});
    }

    TEST_CASE("an operation queued from inside a state's Update applies after every state has updated")
    {
        Log log;
        StateMachine<IGameState> machine;
        machine.Push(makeState("bottom", log, false));
        auto top = makeState("top", log, false);
        FakeState *topRaw = top.get();
        machine.Push(std::move(top));
        machine.Update(FrameTime{});
        log.clear();

        topRaw->onUpdate = [&]
        {
            machine.Push(makeState("overlay", log));
            topRaw->onUpdate = nullptr;
        };
        machine.Update(FrameTime{});

        CHECK(log == Log{"top:update", "bottom:update", "overlay:enter"});
        CHECK(topName(machine) == "overlay");
    }

    TEST_CASE("FindFirst searches from the top and returns the first non-empty result")
    {
        Log log;
        StateMachine<IGameState> machine;
        machine.Push(makeState("A", log));
        machine.Push(makeState("B", log));
        machine.Push(makeState("A", log));
        machine.Update(FrameTime{});

        auto *found = machine.FindFirst([](IGameState *s) -> FakeState *
                                        {
            auto *f = dynamic_cast<FakeState *>(s);
            return (f && f->name() == "A") ? f : nullptr; });
        CHECK(found == machine.Top());

        auto *missing = machine.FindFirst([](IGameState *s) -> FakeState *
                                          {
            auto *f = dynamic_cast<FakeState *>(s);
            return (f && f->name() == "Z") ? f : nullptr; });
        CHECK(missing == nullptr);
    }

    TEST_CASE("Render draws bottom-up inside one beginFrame/endFrame")
    {
        Log log;
        RenderFixture fixture(log);
        StateMachine<IGameState> machine;
        machine.Push(makeState("bottom", log));
        machine.Push(makeState("top", log));
        machine.Update(FrameTime{});
        log.clear();

        machine.Render(fixture.renderSystem, FrameTime{});

        CHECK(log == Log{"bottom:render", "top:render", "renderer:clear", "renderer:present"});
    }

    TEST_CASE("Render skips states below the topmost state that blocks render")
    {
        Log log;
        RenderFixture fixture(log);
        StateMachine<IGameState> machine;
        machine.Push(makeState("bottom", log));
        machine.Push(makeState("middle", log, true, /*blocksRender=*/true));
        machine.Push(makeState("top", log));
        machine.Update(FrameTime{});
        log.clear();

        machine.Render(fixture.renderSystem, FrameTime{});

        CHECK(log == Log{"middle:render", "top:render", "renderer:clear", "renderer:present"});
    }

    TEST_CASE("Render on an empty machine still clears and presents")
    {
        Log log;
        RenderFixture fixture(log);
        StateMachine<IGameState> machine;

        machine.Render(fixture.renderSystem, FrameTime{});

        CHECK(log == Log{"renderer:clear", "renderer:present"});
    }

    TEST_CASE("Update and Render hand every visited state the caller's FrameTime")
    {
        Log log;
        RenderFixture fixture(log);
        StateMachine<IGameState> machine;
        auto bottom = makeState("bottom", log, /*blocksUpdate=*/false);
        auto top = makeState("top", log, /*blocksUpdate=*/false);
        FakeState *bottomPtr = bottom.get();
        FakeState *topPtr = top.get();
        machine.Push(std::move(bottom));
        machine.Push(std::move(top));
        machine.Update(FrameTime{});

        FrameTime frameTime{};
        frameTime.dt = 0.02;
        frameTime.fixedSteps = 1;
        machine.Update(frameTime);
        machine.Render(fixture.renderSystem, frameTime);

        CHECK(bottomPtr->lastUpdate == &frameTime);
        CHECK(topPtr->lastUpdate == &frameTime);
        CHECK(bottomPtr->lastRender == &frameTime);
        CHECK(topPtr->lastRender == &frameTime);
    }
}
