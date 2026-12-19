#pragma once

#include <cstddef>
#include <memory>
#include <string>
#include <unordered_set>
#include <vector>

#include "engine/assets/AssetHandle.h"
#include "engine/ecs/EntityID.h"
#include "engine/events/EventBus.h"
#include "engine/events/SubscriptionSet.h"
#include "engine/utility/LifetimeToken.h"
#include "pokemon_rpg/events/InteractionEvents.h"
#include "pokemon_rpg/domain/interaction/IInteractionPresenter.h"
#include "pokemon_rpg/domain/interaction/StepHandlers.h"

namespace engine { class AssetDatabase; }
namespace engine { class Registry; }

namespace pokemon_rpg
{
class BattleDirector;
class InteractionFlags;
class InventoryService;
struct InteractionAssetMetadata;

// ---------------------------------------------------------------------------
// InteractionDirector — runs one interaction script at a time (domain).
//
// Starts a script on InteractionRequested (delivered in PokemonGame::onFrameEnd)
// and steps through it. A request carries candidates (D53): those whose
// script is missing, empty or a completed one-shot are dropped. One left runs
// at once; two or more are offered with IInteractionPresenter::showChoice (the
// first kMaxPickCandidates, then "Cancel"), and the picked one runs; Cancel
// runs nothing. While the menu is open the director is running, so other
// requests are dropped. Each step is begun by its handler (StepHandlers, D31)
// and is then Done (the next step begins at once) or Running until its done()
// callback runs (Dialogue and Choice through IInteractionPresenter, Battle
// through BattleDirector) or its
// finishAfter() time has passed (Wait, Alert). A branch (If, Choice) enters a step
// list: the director runs a stack of lists, and when a list ends the one below
// it goes on after the step that entered it (D46). Timers count the frame time passed to
// update(), which the session runs in its Update stage, so waits don't advance
// while gameplay is frozen under an overlay. The director knows no step type.
//
// A script that is not "repeatable" runs once per target (D6): when it
// finishes, (targetKey, interactionId) goes into InteractionFlags, and a later
// request for that pair does nothing. A request without a targetKey (an
// interactable not placed by a map) is not tracked. The same flags remember the
// targets the player has beaten, which a step marks and asks for through
// StepContext (D154); they too only for a target with a key. A script is finished when
// its last list ends, whichever branches it took. MapLoaded aborts the
// running script, branches included (not completed, so it can run again), and
// an open pick menu (a later answer to it does nothing), and a request whose
// actor is no longer alive (published before a map load) is ignored.
//
// Owned by GameSession. Registry, InventoryService, BattleDirector and
// InteractionFlags are the same session's members, declared before it; the presenter is owned by
// GameplayState, which destroys the session first; the AssetDatabase and
// EventBus outlive every state. done() callbacks hold a weak token, so one
// that fires after the director is gone, or for a script that was aborted,
// does nothing.
// ---------------------------------------------------------------------------
class InteractionDirector final : private StepContext
{
public:
    // How many candidates the pick menu shows: the choice box has room for
    // four options, and the last is Cancel.
    static constexpr std::size_t kMaxPickCandidates = 3;

    InteractionDirector(engine::Registry &registry, const engine::AssetDatabase &assets, engine::EventBus &events,
                        InventoryService &inventory, BattleDirector &battles, IInteractionPresenter &presenter,
                        InteractionFlags &flags,
                        StepHandlers handlers = StepHandlers::withBuiltinSteps());

    // The subscriptions and callbacks capture `this`.
    InteractionDirector(const InteractionDirector &) = delete;
    InteractionDirector &operator=(const InteractionDirector &) = delete;

    // Advances a running step's finishAfter() timer by dt seconds.
    void update(float dt);

    // A script runs, or the pick menu is open.
    bool isRunning() const { return active_.valid() || picking_; }

private:
    enum class Waiting
    {
        None,     // the current step is done; move on
        Callback, // until the step's done() callback
        Timer,    // until waitLeft_ reaches 0 in update()
    };

    void handleRequested(const InteractionRequested &e);
    // Whether the candidate's script would run: it exists, has steps and isn't a completed one-shot.
    bool runnable(const InteractionCandidate &candidate) const;
    // Starts the candidate's script, which runnable() accepted.
    void start(engine::EntityID actor, const InteractionCandidate &candidate);
    // The pick menu's answer: `index` into picks_, or Cancel past its end.
    void picked(unsigned serial, std::size_t index);
    void abort();
    // One list being run, and the step of it to begin next.
    struct Frame
    {
        const StepList *steps; // the script's, or a branch inside its steps (asset data)
        std::size_t next;
    };

    // Starts steps until one waits or the script ends, then finishes it.
    void runSteps();
    void startStep(const InteractionStep &step);
    // The current step is over: the next one is the step after it, or the
    // first of the list it entered.
    void completeStep();
    // The done() or enterOnDone() callback of the step that had `serial`.
    // `entered` is the list to enter, or null; `after` the seconds until then.
    void stepDone(unsigned serial, const StepList *entered, float after);

    // StepContext, for the handler of the step being begun.
    engine::EntityID actor() const override { return actor_; }
    engine::EntityID target() const override { return target_; }
    InventoryService &inventory() override { return inventory_; }
    BattleDirector &battles() override { return battles_; }
    IInteractionPresenter &presenter() override { return presenter_; }
    engine::EventBus &events() override { return events_; }
    IInteractionPresenter::DoneFn done() override;
    void finishAfter(float seconds) override;
    void enter(const StepList &steps) override;
    EnterFn enterOnDone() override;
    bool targetBeaten() const override;
    BeatenFn onTargetBeaten() override;

    // The running script; active_ must be valid.
    const InteractionAssetMetadata &activeScript() const;

    engine::Registry &registry_;
    const engine::AssetDatabase &assets_;
    engine::EventBus &events_; // outlives every state (see above)
    InventoryService &inventory_;
    BattleDirector &battles_;
    IInteractionPresenter &presenter_;
    InteractionFlags &flags_;
    StepHandlers handlers_;
    std::unordered_set<std::string> warnedTypes_; // step types without a handler, warned once

    engine::AssetHandle<InteractionAssetMetadata> active_; // invalid when no script runs
    engine::EntityID actor_{}; // also the actor of an open pick menu
    engine::EntityID target_{};
    std::string targetKey_; // the running script's target; empty = not tracked
    bool picking_ = false;                    // the pick menu is open
    std::vector<InteractionCandidate> picks_; // what it offers, in menu order
    std::vector<Frame> frames_; // the top one holds the current step; empty when no script runs
    const StepList *entered_ = nullptr; // the list the current step entered, run once it ends
    Waiting waiting_ = Waiting::None;
    float waitLeft_ = 0.f;
    unsigned serial_ = 0; // incremented per begun step and per abort; stale callbacks compare it
    bool inRunSteps_ = false;

    engine::LifetimeToken token_; // guards the pick menu and the done() and enterOnDone() callbacks
    engine::SubscriptionSet subs_;
};

} // namespace pokemon_rpg
