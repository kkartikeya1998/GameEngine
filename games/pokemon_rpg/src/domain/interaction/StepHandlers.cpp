#include "pokemon_rpg/domain/interaction/StepHandlers.h"

#include <algorithm>
#include <cstddef>
#include <string>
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

StepHandlers StepHandlers::withBuiltinSteps()
{
    StepHandlers handlers;
    handlers.add<DialogueStep>(
        [](const DialogueStep &step, StepContext &ctx)
        {
            ctx.presenter().showDialogue(step.text, ctx.done());
            return StepStatus::Running;
        });
    handlers.add<BattleStep>(
        [](const BattleStep &step, StepContext &ctx)
        {
            // `step` is asset data, which outlives the battle. Both callbacks
            // end this step; only the first call counts.
            auto onOutcome = [&step, enter = ctx.enterOnDone(), done = ctx.done()](BattleOutcome outcome)
            {
                switch (outcome)
                {
                case BattleOutcome::Won: enter(step.won); return;
                case BattleOutcome::Lost: enter(step.lost); return;
                case BattleOutcome::Fled: enter(step.fled); return;
                case BattleOutcome::Aborted: break; // a side stopped existing: no branch
                }
                done();
            };
            BattleDirector &battles = ctx.battles();
            Result<void, BattleError> started =
                battles.start(battles.setupAgainst(ctx.actor(), ctx.target()), std::move(onOutcome));
            if (!started)
            {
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
            const bool holds =
                ctx.inventory().count(ctx.actor(), step.hasItem.itemId) >= step.hasItem.quantity;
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
