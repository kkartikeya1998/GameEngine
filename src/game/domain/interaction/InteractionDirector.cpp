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
    frames_.assign(1, Frame{&assets_.get(script).steps, 0});
    entered_ = nullptr;
    waiting_ = Waiting::None;
    ++serial_;
    runSteps();
}

void InteractionDirector::abort()
{
    if (active_)
        LOG_DEBUG("InteractionDirector: map changed, aborting '" + activeScript().name + "'");
    active_ = {};
    actor_ = EntityID{};
    targetKey_.clear();
    frames_.clear();
    entered_ = nullptr;
    waiting_ = Waiting::None;
    waitLeft_ = 0.f;
    ++serial_; // a dialogue or choice still open for the old script no longer advances anything
}

void InteractionDirector::update(float dt)
{
    if (!active_ || waiting_ != Waiting::Timer)
        return;
    waitLeft_ -= dt;
    if (waitLeft_ > 0.f)
        return;
    completeStep();
    runSteps();
}

void InteractionDirector::runSteps()
{
    // A step's done() callback may run before its handler returns (the
    // battle stub). Then stepDone only clears waiting_, and this loop moves
    // on, so steps never recurse into each other.
    inRunSteps_ = true;
    while (active_)
    {
        while (!frames_.empty() && frames_.back().next >= frames_.back().steps->size())
            frames_.pop_back(); // a list ended: the one below goes on after the step that entered it
        if (frames_.empty())
            break;
        startStep(*(*frames_.back().steps)[frames_.back().next]);
        if (waiting_ != Waiting::None)
            break;
        completeStep();
    }
    inRunSteps_ = false;

    if (active_ && frames_.empty())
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
    LOG_TRACE(std::format("RunStep type={} depth={} index={}", step.type, frames_.size(), frames_.back().next));
    ++serial_;
    entered_ = nullptr;
    const StepHandlers::AnyHandler *handler = handlers_.find(step);
    if (!handler)
    {
        if (warnedTypes_.insert(step.type).second)
            LOG_WARNING("InteractionDirector: no handler for step type '" + step.type + "', skipping it");
        waiting_ = Waiting::None;
        return;
    }
    waiting_ = Waiting::Callback; // before the call: done() may run inside it
    if ((*handler)(step, *this) == StepStatus::Done)
        waiting_ = Waiting::None;
    // Running: waiting_ is Callback, Timer (finishAfter), or None if done() already ran.
}

void InteractionDirector::completeStep()
{
    waiting_ = Waiting::None;
    ++frames_.back().next; // the current step is the top list's
    if (entered_)
    {
        frames_.push_back(Frame{entered_, 0});
        entered_ = nullptr;
    }
}

void InteractionDirector::finishAfter(float seconds)
{
    waiting_ = Waiting::Timer;
    waitLeft_ = seconds;
}

void InteractionDirector::enter(const StepList &steps)
{
    entered_ = &steps;
}

const InteractionAssetMetadata &InteractionDirector::activeScript() const
{
    return assets_.get(active_);
}

IInteractionPresenter::DoneFn InteractionDirector::done()
{
    return [alive = std::weak_ptr<int>(alive_), this, serial = serial_]
    {
        if (alive.expired())
            return; // the director (and its session) is gone
        stepDone(serial, nullptr);
    };
}

StepContext::EnterFn InteractionDirector::enterOnDone()
{
    return [alive = std::weak_ptr<int>(alive_), this, serial = serial_](const StepList &steps)
    {
        if (alive.expired())
            return;
        stepDone(serial, &steps);
    };
}

void InteractionDirector::stepDone(unsigned serial, const StepList *entered)
{
    if (serial != serial_ || waiting_ != Waiting::Callback)
        return; // an aborted script's step, an earlier step's, or a second call
    if (entered)
        entered_ = entered;
    waiting_ = Waiting::None;
    if (inRunSteps_)
        return; // runSteps is on the stack and moves on itself
    completeStep();
    runSteps();
}
