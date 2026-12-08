#pragma once

#include <cstddef>
#include <memory>
#include <string>
#include <unordered_set>
#include <vector>

#include "engine/assets/AssetHandle.h"
#include "engine/ecs/EntityID.h"
#include "engine/events/EventBus.h"
#include "game/domain/interaction/IInteractionPresenter.h"
#include "game/domain/interaction/StepHandlers.h"

class AssetDatabase;
class InteractionFlags;
class InventoryService;
class Registry;
struct InteractionAssetMetadata;
struct InteractionRequested;

// ---------------------------------------------------------------------------
// InteractionDirector — runs one interaction script at a time (domain).
//
// Starts a script on InteractionRequested (delivered in PokemonGame::OnFrameEnd)
// and steps through it. Each step is begun by its handler (StepHandlers, D31)
// and is then Done (the next step begins at once) or Running until its done()
// callback runs (Dialogue and Battle, through IInteractionPresenter) or its
// finishAfter() time has passed (Wait). Timers count the frame time passed to
// update(), which the session runs in its Update stage, so waits don't advance
// while gameplay is frozen under an overlay. The director knows no step type.
//
// A script that is not "repeatable" runs once per target (D6): when it
// finishes, (targetKey, interactionId) goes into InteractionFlags, and a later
// request for that pair does nothing. A request without a targetKey (an
// interactable not placed by a map) is not tracked. MapLoaded aborts the
// running script (not completed, so it can run again), and a request whose
// actor is no longer alive (published before a map load) is ignored.
//
// Owned by GameSession. Registry, InventoryService and InteractionFlags are
// the same session's members, declared before it; the presenter is owned by
// GameplayState, which destroys the session first; the AssetDatabase and
// EventBus outlive every state. done() callbacks hold a weak token, so one
// that fires after the director is gone, or for a script that was aborted,
// does nothing.
// ---------------------------------------------------------------------------
class InteractionDirector final : private StepContext
{
public:
    InteractionDirector(Registry &registry, const AssetDatabase &assets, EventBus &events,
                        InventoryService &inventory, IInteractionPresenter &presenter, InteractionFlags &flags,
                        StepHandlers handlers = StepHandlers::withBuiltinSteps());

    // The subscriptions and callbacks capture `this`.
    InteractionDirector(const InteractionDirector &) = delete;
    InteractionDirector &operator=(const InteractionDirector &) = delete;

    // Advances a running step's finishAfter() timer by dt seconds.
    void update(float dt);

    bool isRunning() const { return active_.valid(); }

private:
    enum class Waiting
    {
        None,     // the current step is done; move on
        Callback, // until the step's done() callback
        Timer,    // until waitLeft_ reaches 0 in update()
    };

    void handleRequested(const InteractionRequested &e);
    void abort();
    // Starts steps from stepIndex_ until one waits or the script ends.
    void runSteps();
    void startStep(const InteractionStep &step);
    // The done() callback of the step started in `run` at `step`.
    void stepDone(unsigned run, std::size_t step);

    // StepContext, for the handler of the step being begun.
    EntityID actor() const override { return actor_; }
    InventoryService &inventory() override { return inventory_; }
    IInteractionPresenter &presenter() override { return presenter_; }
    IInteractionPresenter::DoneFn done() override;
    void finishAfter(float seconds) override;

    // The running script; active_ must be valid.
    const InteractionAssetMetadata &activeScript() const;

    Registry &registry_;
    const AssetDatabase &assets_;
    InventoryService &inventory_;
    IInteractionPresenter &presenter_;
    InteractionFlags &flags_;
    StepHandlers handlers_;
    std::unordered_set<std::string> warnedTypes_; // step types without a handler, warned once

    AssetHandle<InteractionAssetMetadata> active_; // invalid when no script runs
    EntityID actor_{};
    std::string targetKey_; // the running script's target; empty = not tracked
    std::size_t stepIndex_ = 0;
    Waiting waiting_ = Waiting::None;
    float waitLeft_ = 0.f;
    unsigned run_ = 0;     // incremented per started or aborted script; stale callbacks compare it
    bool inRunSteps_ = false;

    std::shared_ptr<int> alive_ = std::make_shared<int>(0); // callbacks hold a weak_ptr to it
    std::vector<Subscription> subs_; // last: released first, before the members they reach
};
