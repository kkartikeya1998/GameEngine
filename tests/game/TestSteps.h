#pragma once
// Step types that exist only in tests, added without touching
// InteractionDirector (S21's "done when"): "count" adds n to a counter and is
// Done at once; "signal" is Running until the test calls the done() callback
// it kept. fixtures/custom_steps.json uses them ("countThenSignal",
// "countThenGift"); fixtures/broken/custom_steps.json has a "count" with n 0.
#include <vector>

#include "game/content/metadata/StepRegistry.h"
#include "game/domain/interaction/StepHandlers.h"

namespace TestSteps
{
    struct CountStep : InteractionStep
    {
        int n = 0;
    };

    struct SignalStep : InteractionStep
    {
    };

    // The built-in steps plus "count" (n >= 1 required) and "signal".
    inline StepRegistry registry()
    {
        StepRegistry steps = StepRegistry::withBuiltinSteps();
        steps.add<CountStep>(
            "count",
            [](const nlohmann::json &j)
            {
                CountStep s;
                s.n = j.at("n").get<int>();
                return s;
            },
            [](const CountStep &s, StepCheck &check) { check.expect(s.n >= 1, "n must be >= 1"); });
        steps.add<SignalStep>("signal", [](const nlohmann::json &) { return SignalStep{}; });
        return steps;
    }

    // What the test handlers did, for the test to read and drive.
    struct Log
    {
        int count = 0;                                // sum of every count step's n
        std::vector<IInteractionPresenter::DoneFn> signals; // done() of each signal step begun
    };

    // The built-in handlers plus those of "count" and "signal", writing to `log`
    // (which must outlive the handlers).
    inline StepHandlers handlers(Log &log)
    {
        StepHandlers handlers = StepHandlers::withBuiltinSteps();
        handlers.add<CountStep>(
            [&log](const CountStep &step, StepContext &)
            {
                log.count += step.n;
                return StepStatus::Done;
            });
        handlers.add<SignalStep>(
            [&log](const SignalStep &, StepContext &ctx)
            {
                log.signals.push_back(ctx.done());
                return StepStatus::Running;
            });
        return handlers;
    }
}
