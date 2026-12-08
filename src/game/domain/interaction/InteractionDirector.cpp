#include "game/domain/interaction/InteractionDirector.h"

#include <format>

#include "engine/assets/AssetDatabase.h"
#include "engine/ecs/Registry.h"
#include "engine/logging/Logger.h"
#include "game/content/metadata/InteractionAssetMetadata.h"
#include "game/domain/inventory/InventoryService.h"
#include "game/events/GameEvents.h"

InteractionDirector::InteractionDirector(Registry &registry, const AssetDatabase &assets, EventBus &events,
                                         InventoryService &inventory, IInteractionPresenter &presenter)
    : registry_(registry), assets_(assets), inventory_(inventory), presenter_(presenter)
{
    subs_.push_back(events.subscribe<InteractionRequested>(
        [this](const InteractionRequested &e) { handleRequested(e); }));
    subs_.push_back(events.subscribe<MapLoaded>([this](const MapLoaded &) { abort(); }));
}

void InteractionDirector::handleRequested(const InteractionRequested &e)
{
    if (active_)
        return; // ignore re-triggers mid-interaction
    if (!registry_.alive(e.actor))
    {
        // Published before a map load cleared the registry (same frame).
        LOG_DEBUG(std::format("InteractionDirector: '{}' requested by a dead actor, ignored", e.interactionId));
        return;
    }

    const AssetHandle<InteractionAssetMetadata> script = assets_.handle<InteractionAssetMetadata>(e.interactionId);
    LOG_TRACE("findInteraction(" + e.interactionId + ") -> " +
              (script ? "FOUND, steps=" + std::to_string(assets_.get(script).steps.size()) : "NULLPTR"));
    if (!script || assets_.get(script).steps.empty())
        return;

    active_ = script;
    actor_ = e.actor;
    stepIndex_ = 0;
    waiting_ = Waiting::None;
    ++run_;
    runSteps();
}

void InteractionDirector::abort()
{
    if (active_)
        LOG_DEBUG("InteractionDirector: map changed, aborting '" + activeScript().name + "'");
    active_ = {};
    actor_ = EntityID{};
    stepIndex_ = 0;
    waiting_ = Waiting::None;
    waitLeft_ = 0.f;
    ++run_; // a dialogue still open for the old script no longer advances anything
}

void InteractionDirector::update(float dt)
{
    if (!active_ || waiting_ != Waiting::Timer)
        return;
    waitLeft_ -= dt;
    if (waitLeft_ > 0.f)
        return;
    waiting_ = Waiting::None;
    ++stepIndex_;
    runSteps();
}

void InteractionDirector::runSteps()
{
    // A presenter may call onDone before returning (the battle stub). Then
    // presenterDone only clears waiting_, and this loop moves on, so steps
    // never recurse into each other.
    inRunSteps_ = true;
    while (active_ && stepIndex_ < activeScript().steps.size())
    {
        startStep(activeScript().steps[stepIndex_]);
        if (waiting_ != Waiting::None)
            break;
        ++stepIndex_;
    }
    inRunSteps_ = false;

    if (active_ && stepIndex_ >= activeScript().steps.size())
    {
        LOG_TRACE("InteractionDirector: '" + activeScript().name + "' finished");
        active_ = {};
        actor_ = EntityID{};
    }
}

void InteractionDirector::startStep(const InteractionStepData &step)
{
    LOG_TRACE("RunStep type=" + std::to_string(static_cast<int>(step.type)) + " stepIndex=" +
              std::to_string(stepIndex_));
    switch (step.type)
    {
    case InteractionStepType::Dialogue:
        waiting_ = Waiting::Presenter; // before the call: onDone may run inside it
        presenter_.showDialogue(step.text, doneCallback());
        break;
    case InteractionStepType::Battle:
        waiting_ = Waiting::Presenter;
        presenter_.startBattle(step.trainerId, doneCallback());
        break;
    case InteractionStepType::Animation:
        // TODO: needs AnimationSystem access for a one-shot clip
        break;
    case InteractionStepType::Wait:
        waiting_ = Waiting::Timer;
        waitLeft_ = step.waitSeconds;
        break;
    case InteractionStepType::GrantItem:
    {
        // The grant publishes the ItemGranted fact itself.
        Result<int, InventoryError> granted = inventory_.grant(actor_, step.itemId, step.quantity);
        if (!granted)
            LOG_WARNING("InteractionDirector: GrantItem refused — " + granted.error().toString());
        break;
    }
    }
}

const InteractionAssetMetadata &InteractionDirector::activeScript() const
{
    return assets_.get(active_);
}

IInteractionPresenter::DoneFn InteractionDirector::doneCallback()
{
    return [alive = std::weak_ptr<int>(alive_), this, run = run_, step = stepIndex_]
    {
        if (alive.expired())
            return; // the director (and its session) is gone
        presenterDone(run, step);
    };
}

void InteractionDirector::presenterDone(unsigned run, std::size_t step)
{
    if (run != run_ || step != stepIndex_ || waiting_ != Waiting::Presenter)
        return; // an aborted script's step, or onDone called twice
    waiting_ = Waiting::None;
    if (inRunSteps_)
        return; // runSteps is on the stack and moves on itself
    ++stepIndex_;
    runSteps();
}
