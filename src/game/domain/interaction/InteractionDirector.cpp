#include "game/domain/interaction/InteractionDirector.h"

#include <format>
#include <utility>

#include "engine/assets/AssetDatabase.h"
#include "engine/ecs/Registry.h"
#include "engine/logging/Logger.h"
#include "game/content/metadata/InteractionAssetMetadata.h"
#include "game/domain/interaction/InteractionFlags.h"
#include "game/events/GameEvents.h"

InteractionDirector::InteractionDirector(Registry &registry, const AssetDatabase &assets, EventBus &events,
                                         InventoryService &inventory, IInteractionPresenter &presenter,
                                         InteractionFlags &flags, StepHandlers handlers)
    : registry_(registry), assets_(assets), inventory_(inventory), presenter_(presenter), flags_(flags),
      handlers_(std::move(handlers))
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
    if (!assets_.get(script).repeatable && !e.targetKey.empty() && flags_.completed(e.targetKey, e.interactionId))
    {
        LOG_TRACE(std::format("InteractionDirector: '{}' already completed for target '{}', ignored", e.interactionId,
                              e.targetKey));
        return;
    }

    active_ = script;
    actor_ = e.actor;
    targetKey_ = e.targetKey;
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
    targetKey_.clear();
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
    // A step's done() callback may run before its handler returns (the
    // battle stub). Then stepDone only clears waiting_, and this loop moves
    // on, so steps never recurse into each other.
    inRunSteps_ = true;
    while (active_ && stepIndex_ < activeScript().steps.size())
    {
        startStep(*activeScript().steps[stepIndex_]);
        if (waiting_ != Waiting::None)
            break;
        ++stepIndex_;
    }
    inRunSteps_ = false;

    if (active_ && stepIndex_ >= activeScript().steps.size())
    {
        const InteractionAssetMetadata &script = activeScript();
        LOG_TRACE("InteractionDirector: '" + script.name + "' finished");
        if (!script.repeatable && !targetKey_.empty())
            flags_.markCompleted(targetKey_, script.name);
        active_ = {};
        actor_ = EntityID{};
        targetKey_.clear();
    }
}

void InteractionDirector::startStep(const InteractionStep &step)
{
    LOG_TRACE(std::format("RunStep type={} stepIndex={}", step.type, stepIndex_));
    const StepHandlers::AnyHandler *handler = handlers_.find(step);
    if (!handler)
    {
        if (warnedTypes_.insert(step.type).second)
            LOG_WARNING("InteractionDirector: no handler for step type '" + step.type + "', skipping it");
        return;
    }
    waiting_ = Waiting::Callback; // before the call: done() may run inside it
    if ((*handler)(step, *this) == StepStatus::Done)
        waiting_ = Waiting::None;
    // Running: waiting_ is Callback, Timer (finishAfter), or None if done() already ran.
}

void InteractionDirector::finishAfter(float seconds)
{
    waiting_ = Waiting::Timer;
    waitLeft_ = seconds;
}

const InteractionAssetMetadata &InteractionDirector::activeScript() const
{
    return assets_.get(active_);
}

IInteractionPresenter::DoneFn InteractionDirector::done()
{
    return [alive = std::weak_ptr<int>(alive_), this, run = run_, step = stepIndex_]
    {
        if (alive.expired())
            return; // the director (and its session) is gone
        stepDone(run, step);
    };
}

void InteractionDirector::stepDone(unsigned run, std::size_t step)
{
    if (run != run_ || step != stepIndex_ || waiting_ != Waiting::Callback)
        return; // an aborted script's step, or onDone called twice
    waiting_ = Waiting::None;
    if (inRunSteps_)
        return; // runSteps is on the stack and moves on itself
    ++stepIndex_;
    runSteps();
}
