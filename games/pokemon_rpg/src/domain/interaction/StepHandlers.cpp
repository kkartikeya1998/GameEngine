#include "pokemon_rpg/domain/interaction/StepHandlers.h"

#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "engine/events/EventBus.h"
#include "engine/logging/Logger.h"
#include "pokemon_rpg/domain/battle/BattleDirector.h"
#include "pokemon_rpg/domain/inventory/InventoryService.h"
#include "pokemon_rpg/events/BattleEvents.h"
#include "pokemon_rpg/events/InteractionEvents.h"

namespace pokemon_rpg
{
using engine::Result;

namespace
{
    // `text` with the name of who was caught last in place of each kCaughtPlaceholder.
    std::string withCaughtName(std::string text, const BattleDirector &battles)
    {
        const std::string name = battles.caughtName();
        if (name.empty())
            return text;
        for (std::size_t at = text.find(kCaughtPlaceholder); at != std::string::npos;
             at = text.find(kCaughtPlaceholder, at + name.size()))
            text.replace(at, kCaughtPlaceholder.size(), name);
        return text;
    }
}

StepHandlers StepHandlers::withBuiltinSteps()
{
    StepHandlers handlers;
    handlers.add<DialogueStep>(
        [](const DialogueStep &step, StepContext &ctx)
        {
            ctx.presenter().showDialogue(withCaughtName(step.text, ctx.battles()), ctx.done());
            return StepStatus::Running;
        });
    handlers.add<BattleStep>(
        [](const BattleStep &step, StepContext &ctx)
        {
            BattleDirector &battles = ctx.battles();
            const BattleSetup setup = battles.setupAgainst(ctx.actor(), ctx.target());
            // `step` is asset data, which outlives the battle. enter and done
            // end this step; only the first call counts. The director makes the call itself,
            // so it is there.
            auto onOutcome = [&step, team = setup.team, beaten = ctx.onTargetBeaten(), enter = ctx.enterOnDone(),
                              done = ctx.done()](BattleOutcome outcome)
            {
                switch (outcome)
                {
                case BattleOutcome::Won:
                    if (team)
                        beaten(); // a leader only (D154), and before enter, which runs the next steps
                    enter(step.won);
                    return;
                case BattleOutcome::Lost: enter(step.lost); return;
                case BattleOutcome::Fled: enter(step.fled); return;
                case BattleOutcome::Caught: enter(step.caught); return;
                case BattleOutcome::Aborted: break; // a side stopped existing: no branch
                }
                done();
            };
            Result<void, BattleError> started = battles.start(setup, std::move(onOutcome));
            if (!started)
            {
                if (started.error() == BattleError::Dead) // caught since the script began (wild_pokemon WP09)
                {
                    LOG_DEBUG("InteractionDirector: no battle, a side is gone");
                    return StepStatus::Done;
                }
                LOG_WARNING(std::string("InteractionDirector: battle refused — ") + std::string(describe(started.error())));
                return StepStatus::Done;
            }
            return StepStatus::Running;
        });
    handlers.add<WaitStep>(
        [](const WaitStep &step, StepContext &ctx)
        {
            ctx.finishAfter(step.seconds);
            return StepStatus::Running;
        });
    handlers.add<AlertStep>(
        [](const AlertStep &step, StepContext &ctx)
        {
            // Presentation shows the "!"; the script only waits, and gameplay goes on.
            ctx.events().publish(Alerted{ctx.target(), step.seconds});
            ctx.finishAfter(step.seconds);
            return StepStatus::Running;
        });
    handlers.add<GrantItemStep>(
        [](const GrantItemStep &step, StepContext &ctx)
        {
            // The grant publishes the ItemGranted fact itself.
            Result<int, InventoryError> granted = ctx.inventory().grant(ctx.actor(), step.itemId, step.quantity);
            if (!granted)
                LOG_WARNING("InteractionDirector: GrantItem refused — " + granted.error().toString());
            return StepStatus::Done;
        });
    handlers.add<TakeItemStep>(
        [](const TakeItemStep &step, StepContext &ctx)
        {
            // All or nothing; a trade checks first with an "if".
            Result<int, InventoryError> taken = ctx.inventory().take(ctx.actor(), step.itemId, step.quantity);
            if (!taken)
                LOG_WARNING("InteractionDirector: TakeItem refused — " + taken.error().toString());
            return StepStatus::Done;
        });
    handlers.add<IfStep>(
        [](const IfStep &step, StepContext &ctx)
        {
            bool holds = false;
            if (const auto *hasItem = std::get_if<HasItemCondition>(&step.condition))
                holds = ctx.inventory().count(ctx.actor(), hasItem->itemId) >= hasItem->quantity;
            else if (const auto *beaten = std::get_if<BeatenCondition>(&step.condition))
                holds = ctx.targetBeaten() == beaten->beaten;
            ctx.enter(holds ? step.thenSteps : step.elseSteps);
            return StepStatus::Done;
        });
    handlers.add<ChoiceStep>(
        [](const ChoiceStep &step, StepContext &ctx)
        {
            std::vector<std::string> labels;
            for (const ChoiceStep::Option &option : step.options)
                labels.push_back(option.label);
            // `step` is asset data, which outlives every presenter callback.
            ctx.presenter().showChoice(step.text, std::move(labels),
                                       [&step, enter = ctx.enterOnDone()](std::size_t index)
                                       {
                                           // A presenter's index is in range; the last option if not.
                                           index = std::min(index, step.options.size() - 1);
                                           enter(step.options[index].steps);
                                       });
            return StepStatus::Running;
        });
    handlers.add<AnimationStep>(
        [](const AnimationStep &step, StepContext &)
        {
            // TODO: needs AnimationSystem access for a one-shot clip
            LOG_TRACE("InteractionDirector: animation '" + step.animationId + "' not implemented, skipped");
            return StepStatus::Done;
        });
    return handlers;
}

} // namespace pokemon_rpg
