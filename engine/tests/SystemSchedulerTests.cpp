// Tests for SystemScheduler (engine/ecs/SystemScheduler.h): stage order, insertion order, fixed-step repetition.
#include <doctest/doctest.h>

#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "engine/ecs/SystemScheduler.h"

namespace engine
{
namespace
{
    struct Call
    {
        std::string name;
        float dt;
    };

    struct Ctx
    {
        std::vector<Call> calls;
    };

    SystemScheduler<Ctx>::Fn record(std::string name)
    {
        return [name](Ctx &ctx, float dt) { ctx.calls.push_back({name, dt}); };
    }

    FrameTime frame(double dt, int fixedSteps, double fixedDt = 1.0 / 60.0)
    {
        FrameTime ft{};
        ft.dt = dt;
        ft.fixedDt = fixedDt;
        ft.fixedSteps = fixedSteps;
        return ft;
    }

    std::vector<std::string> names(const Ctx &ctx)
    {
        std::vector<std::string> out;
        for (const Call &call : ctx.calls)
            out.push_back(call.name);
        return out;
    }
}

TEST_SUITE("SystemScheduler")
{
    TEST_CASE("stages run in enum order regardless of registration order")
    {
        SystemScheduler<Ctx> scheduler;
        scheduler.add(Stage::Presentation, "present", record("present"));
        scheduler.add(Stage::PostUpdate, "post", record("post"));
        scheduler.add(Stage::Update, "update", record("update"));
        scheduler.add(Stage::FixedUpdate, "fixed", record("fixed"));
        scheduler.add(Stage::Input, "input", record("input"));

        Ctx ctx;
        scheduler.runFrame(ctx, frame(0.016, 1));

        CHECK(names(ctx) == std::vector<std::string>{"input", "fixed", "update", "post", "present"});
    }

    TEST_CASE("systems in one stage run in insertion order")
    {
        SystemScheduler<Ctx> scheduler;
        scheduler.add(Stage::Update, "c", record("c"));
        scheduler.add(Stage::Update, "a", record("a"));
        scheduler.add(Stage::Update, "b", record("b"));

        Ctx ctx;
        scheduler.runFrame(ctx, frame(0.016, 0));

        CHECK(names(ctx) == std::vector<std::string>{"c", "a", "b"});
    }

    TEST_CASE("FixedUpdate runs fixedSteps times with fixedDt, the other stages once with dt")
    {
        SystemScheduler<Ctx> scheduler;
        scheduler.add(Stage::Input, "input", record("input"));
        scheduler.add(Stage::FixedUpdate, "move", record("move"));
        scheduler.add(Stage::FixedUpdate, "ai", record("ai"));
        scheduler.add(Stage::Update, "update", record("update"));
        scheduler.add(Stage::Presentation, "present", record("present"));

        Ctx ctx;
        scheduler.runFrame(ctx, frame(0.05, 3, 1.0 / 60.0));

        // The whole FixedUpdate stage repeats per step, so the systems interleave.
        CHECK(names(ctx) == std::vector<std::string>{"input", "move", "ai", "move", "ai", "move", "ai", "update",
                                                     "present"});
        for (const Call &call : ctx.calls)
        {
            CAPTURE(call.name);
            if (call.name == "move" || call.name == "ai")
                CHECK(call.dt == doctest::Approx(1.0f / 60.0f));
            else
                CHECK(call.dt == doctest::Approx(0.05f));
        }
    }

    TEST_CASE("zero fixed steps skips FixedUpdate but runs every other stage")
    {
        SystemScheduler<Ctx> scheduler;
        scheduler.add(Stage::Input, "input", record("input"));
        scheduler.add(Stage::FixedUpdate, "fixed", record("fixed"));
        scheduler.add(Stage::Update, "update", record("update"));
        scheduler.add(Stage::PostUpdate, "post", record("post"));
        scheduler.add(Stage::Presentation, "present", record("present"));

        Ctx ctx;
        scheduler.runFrame(ctx, frame(0.004, 0));

        CHECK(names(ctx) == std::vector<std::string>{"input", "update", "post", "present"});
    }

    TEST_CASE("an empty scheduler runs a frame without doing anything")
    {
        SystemScheduler<Ctx> scheduler;
        Ctx ctx;
        scheduler.runFrame(ctx, frame(0.016, 5));
        CHECK(ctx.calls.empty());
        CHECK(scheduler.size() == 0);
    }

    TEST_CASE("order lists each stage's names in run order")
    {
        SystemScheduler<Ctx> scheduler;
        scheduler.add(Stage::FixedUpdate, "PlayerMovement", record("p"));
        scheduler.add(Stage::Presentation, "Camera", record("c"));
        scheduler.add(Stage::FixedUpdate, "CreatureAI", record("ai"));

        CHECK(scheduler.order(Stage::FixedUpdate) == std::vector<std::string_view>{"PlayerMovement", "CreatureAI"});
        CHECK(scheduler.order(Stage::Presentation) == std::vector<std::string_view>{"Camera"});
        CHECK(scheduler.order(Stage::Input).empty());
        CHECK(scheduler.size() == 3);
    }

    TEST_CASE("the same scheduler runs against whichever context it is given")
    {
        SystemScheduler<Ctx> scheduler;
        scheduler.add(Stage::Update, "update", record("update"));

        Ctx first;
        Ctx second;
        scheduler.runFrame(first, frame(0.016, 0));
        scheduler.runFrame(second, frame(0.016, 0));
        scheduler.runFrame(second, frame(0.016, 0));

        CHECK(first.calls.size() == 1);
        CHECK(second.calls.size() == 2);
    }

    TEST_CASE("a system that throws leaves the scheduler usable")
    {
        SystemScheduler<Ctx> scheduler;
        bool fail = true;
        scheduler.add(Stage::Update, "flaky", [&fail](Ctx &, float) {
            if (fail)
                throw std::runtime_error("boom");
        });

        Ctx ctx;
        CHECK_THROWS_AS(scheduler.runFrame(ctx, frame(0.016, 0)), std::runtime_error);

        fail = false;
        scheduler.add(Stage::Update, "after", record("after")); // would assert if still marked running
        scheduler.runFrame(ctx, frame(0.016, 0));
        CHECK(names(ctx) == std::vector<std::string>{"after"});
    }

    TEST_CASE("stageName names every stage")
    {
        CHECK(stageName(Stage::Input) == "Input");
        CHECK(stageName(Stage::FixedUpdate) == "FixedUpdate");
        CHECK(stageName(Stage::Update) == "Update");
        CHECK(stageName(Stage::PostUpdate) == "PostUpdate");
        CHECK(stageName(Stage::Presentation) == "Presentation");
    }
}

} // namespace engine
