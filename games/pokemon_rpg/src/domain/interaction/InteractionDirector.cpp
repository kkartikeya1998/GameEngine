#include "pokemon_rpg/domain/interaction/InteractionDirector.h"

#include <format>
#include <utility>

#include "engine/assets/AssetDatabase.h"
#include "engine/ecs/Registry.h"
#include "engine/logging/Logger.h"
#include "pokemon_rpg/content/metadata/InteractionAssetMetadata.h"
#include "pokemon_rpg/domain/interaction/InteractionFlags.h"
#include "pokemon_rpg/events/InteractionEvents.h"
#include "pokemon_rpg/events/WorldEvents.h"

namespace pokemon_rpg
{
using engine::AssetDatabase;
using engine::AssetHandle;
using engine::EntityID;
using engine::EventBus;
using engine::Registry;

InteractionDirector::InteractionDirector(Registry &registry, const AssetDatabase &assets, EventBus &events,
                                         InventoryService &inventory, BattleDirector &battles,
                                         IInteractionPresenter &presenter, InteractionFlags &flags,
                                         StepHandlers handlers)
    : registry_(registry), assets_(assets), events_(events), inventory_(inventory), battles_(battles), presenter_(presenter),
      flags_(flags),
      handlers_(std::move(handlers))
{
    subs_.add(events.subscribe<InteractionRequested>(
        [this](const InteractionRequested &e) { handleRequested(e); }));
    subs_.add(events.subscribe<MapLoaded>([this](const MapLoaded &) { abort(); }));
}

void InteractionDirector::handleRequested(const InteractionRequested &e)
{
    if (isRunning())
        return; // ignore re-triggers mid-interaction, and while the pick menu is open
    if (!registry_.alive(e.actor))
    {
        // Published before a map load cleared the registry (same frame).
        LOG_DEBUG("InteractionDirector: a request by a dead actor, ignored");
        return;
    }

    std::vector<InteractionCandidate> candidates;
    for (const InteractionCandidate &candidate : e.candidates)
        if (runnable(candidate))
            candidates.push_back(candidate);
    if (candidates.empty())
        return;
    if (candidates.size() == 1)
    {
        start(e.actor, candidates.front());
        return;
    }

    if (candidates.size() > kMaxPickCandidates)
        candidates.resize(kMaxPickCandidates); // the nearest ones
    std::vector<std::string> labels;
    for (const InteractionCandidate &candidate : candidates)
        labels.push_back(candidate.label.empty() ? candidate.interactionId : candidate.label);
    labels.emplace_back("Cancel");

    picking_ = true; // before the call: the answer may come inside it
    actor_ = e.actor;
    picks_ = std::move(candidates);
    presenter_.showChoice("", std::move(labels),
                          token_.guard([this, serial = ++serial_](std::size_t index) { picked(serial, index); }));
}

bool InteractionDirector::runnable(const InteractionCandidate &candidate) const
{
    const AssetHandle<InteractionAssetMetadata> script = assets_.handle<InteractionAssetMetadata>(candidate.interactionId);
    LOG_TRACE("findInteraction(" + candidate.interactionId + ") -> " +
              (script ? "FOUND, steps=" + std::to_string(assets_.get(script).steps.size()) : "NULLPTR"));
    if (!script || assets_.get(script).steps.empty())
        return false;
    if (!assets_.get(script).repeatable && !candidate.targetKey.empty() &&
        flags_.completed(candidate.targetKey, candidate.interactionId))
    {
        LOG_TRACE(std::format("InteractionDirector: '{}' already completed for target '{}', dropped",
                              candidate.interactionId, candidate.targetKey));
        return false;
    }
    return true;
}

void InteractionDirector::picked(unsigned serial, std::size_t index)
{
    if (serial != serial_ || !picking_)
        return; // an aborted menu's answer, or a second one
    picking_ = false;
    const EntityID actor = actor_;
    actor_ = EntityID{};
    std::vector<InteractionCandidate> picks = std::move(picks_);
    picks_.clear();
    if (index >= picks.size())
        return; // Cancel
    start(actor, picks[index]);
}

void InteractionDirector::start(EntityID actor, const InteractionCandidate &candidate)
{
    active_ = assets_.handle<InteractionAssetMetadata>(candidate.interactionId);
    actor_ = actor;
    target_ = candidate.target;
    targetKey_ = candidate.targetKey;
    frames_.assign(1, Frame{&assets_.get(active_).steps, 0});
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
    target_ = EntityID{};
    targetKey_.clear();
    picking_ = false;
    picks_.clear();
    frames_.clear();
    entered_ = nullptr;
    waiting_ = Waiting::None;
    waitLeft_ = 0.f;
    ++serial_; // a dialogue, choice or pick menu still open for the old script no longer advances anything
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
    // A step's done() callback may run before its handler returns (a
    // presenter that finishes at once). Then stepDone only clears waiting_, and this loop moves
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
        target_ = EntityID{};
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
    return token_.guard([this, serial = serial_] { stepDone(serial, nullptr, 0.f); });
}

StepContext::EnterFn InteractionDirector::enterOnDone()
{
    return token_.guard([this, serial = serial_](const StepList &steps, float after) { stepDone(serial, &steps, after); });
}

bool InteractionDirector::targetBeaten() const
{
    return !targetKey_.empty() && flags_.beaten(targetKey_);
}

StepContext::BeatenFn InteractionDirector::onTargetBeaten()
{
    return token_.guard([this, serial = serial_]
    {
        if (serial != serial_ || targetKey_.empty())
            return; // an earlier step's or an aborted script's, or a target that isn't tracked
        LOG_DEBUG(std::format("InteractionDirector: '{}' is beaten", targetKey_));
        flags_.markBeaten(targetKey_);
    });
}

void InteractionDirector::stepDone(unsigned serial, const StepList *entered, float after)
{
    if (serial != serial_ || waiting_ != Waiting::Callback)
        return; // an aborted script's step, an earlier step's, or a second call
    if (entered)
        entered_ = entered;
    if (after > 0.f)
    {
        finishAfter(after); // update() ends the step and enters the list
        return;
    }
    waiting_ = Waiting::None;
    if (inRunSteps_)
        return; // runSteps is on the stack and moves on itself
    completeStep();
    runSteps();
}

} // namespace pokemon_rpg
