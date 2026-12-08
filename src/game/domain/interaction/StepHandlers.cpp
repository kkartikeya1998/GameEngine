#include "game/domain/interaction/StepHandlers.h"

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
    handlers.add<AnimationStep>(
        [](const AnimationStep &step, StepContext &)
        {
            // TODO: needs AnimationSystem access for a one-shot clip
            LOG_TRACE("InteractionDirector: animation '" + step.animationId + "' not implemented, skipped");
            return StepStatus::Done;
        });
    return handlers;
}
