#include "game/domain/interaction/StepHandlers.h"

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

#include "engine/logging/Logger.h"
#include "game/domain/inventory/InventoryService.h"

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
            ctx.presenter().startBattle(step.trainerId, ctx.done());
            return StepStatus::Running;
        });
    handlers.add<WaitStep>(
        [](const WaitStep &step, StepContext &ctx)
        {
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
