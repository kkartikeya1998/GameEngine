#pragma once

#include <cstddef>
#include <memory>
#include <vector>

#include "engine/assets/AssetHandle.h"
#include "engine/ecs/EntityID.h"
#include "engine/events/EventBus.h"
#include "game/domain/interaction/IInteractionPresenter.h"

class AssetDatabase;
class InventoryService;
class Registry;
struct InteractionAssetMetadata;
struct InteractionRequested;
struct InteractionStepData;

// ---------------------------------------------------------------------------
// InteractionDirector — runs one interaction script at a time (domain).
//
// Starts a script on InteractionRequested (delivered in PokemonGame::OnFrameEnd)
// and steps through it: Dialogue and Battle go through IInteractionPresenter
// and wait for its onDone; GrantItem calls InventoryService::grant; Wait counts
// the frame time passed to update(), which the session runs in its Update
// stage, so waits don't advance while gameplay is frozen under an overlay.
// MapLoaded aborts the running script, and a request whose actor is no longer
// alive (published before a map load) is ignored.
//
// Owned by GameSession. Registry and InventoryService are the same session's
// members, declared before it; the presenter is owned by GameplayState, which
// destroys the session first; the AssetDatabase and EventBus outlive every
// state. onDone callbacks hold a weak token, so one that fires after the
// director is gone, or for a script that was aborted, does nothing.
// ---------------------------------------------------------------------------
class InteractionDirector
{
public:
    InteractionDirector(Registry &registry, const AssetDatabase &assets, EventBus &events,
                        InventoryService &inventory, IInteractionPresenter &presenter);

    // The subscriptions and callbacks capture `this`.
    InteractionDirector(const InteractionDirector &) = delete;
    InteractionDirector &operator=(const InteractionDirector &) = delete;

    // Advances a running Wait step by dt seconds.
    void update(float dt);

    bool isRunning() const { return active_.valid(); }

private:
    enum class Waiting
    {
        None,      // the current step is done; move on
        Presenter, // until the presenter's onDone
        Timer,     // until waitLeft_ reaches 0 in update()
    };

    void handleRequested(const InteractionRequested &e);
    void abort();
    // Starts steps from stepIndex_ until one waits or the script ends.
    void runSteps();
    void startStep(const InteractionStepData &step);
    // The presenter's onDone for the step started in `run` at `step`.
    void presenterDone(unsigned run, std::size_t step);
    IInteractionPresenter::DoneFn doneCallback();
    // The running script; active_ must be valid.
    const InteractionAssetMetadata &activeScript() const;

    Registry &registry_;
    const AssetDatabase &assets_;
    InventoryService &inventory_;
    IInteractionPresenter &presenter_;

    AssetHandle<InteractionAssetMetadata> active_; // invalid when no script runs
    EntityID actor_{};
    std::size_t stepIndex_ = 0;
    Waiting waiting_ = Waiting::None;
    float waitLeft_ = 0.f;
    unsigned run_ = 0;     // incremented per started or aborted script; stale callbacks compare it
    bool inRunSteps_ = false;

    std::shared_ptr<int> alive_ = std::make_shared<int>(0); // callbacks hold a weak_ptr to it
    std::vector<Subscription> subs_; // last: released first, before the members they reach
};
