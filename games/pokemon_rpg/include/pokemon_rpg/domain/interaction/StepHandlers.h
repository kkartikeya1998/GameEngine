#pragma once

#include <functional>

#include "engine/ecs/EntityID.h"
#include "engine/utility/TypeDispatcher.h"
#include "pokemon_rpg/content/metadata/InteractionSteps.h"
#include "pokemon_rpg/domain/interaction/IInteractionPresenter.h"

namespace engine { class EventBus; }

namespace pokemon_rpg
{
class BattleDirector;
class InventoryService;

/// @file
/// How interaction steps run: the handler of each step type (StepHandlers)
/// and what a handler may use (StepContext).

/// What a step handler returns from begin: Done moves on to the next step at
/// once; Running waits until the step's done() callback runs or its
/// finishAfter() time has passed. A Running step that arranges neither waits
/// until the script is aborted.
enum class StepStatus
{
    Done,
    Running,
};

/// What a step handler may use while it begins its step. Implemented by
/// InteractionDirector; valid only during the handler call (the callbacks from
/// done(), enterOnDone() and onTargetBeaten() may be kept and called later, once).
class StepContext
{
public:
    /// Who started the interaction (the player).
    virtual engine::EntityID actor() const = 0;
    /// What the interaction is about: the entity whose option was run (the
    /// user itself for an item's script). May have died since it started.
    virtual engine::EntityID target() const = 0;
    virtual InventoryService &inventory() = 0;
    virtual BattleDirector &battles() = 0;
    virtual IInteractionPresenter &presenter() = 0;
    /// The bus, for the facts a step reports (Alerted).
    virtual engine::EventBus &events() = 0;
    /// A callback that finishes this step. It may run before the handler
    /// returns, later, or never (an aborted script's callback does nothing).
    virtual IInteractionPresenter::DoneFn done() = 0;
    /// Finishes this step after `seconds` of update() time (gameplay time).
    virtual void finishAfter(float seconds) = 0;

    /// Runs `steps` once this step ends, then the steps after this one (D46):
    /// a branch. At most one list per step; a later call replaces it. `steps`
    /// must outlive the script: a list inside the step's own data does (the
    /// asset database is immutable).
    virtual void enter(const StepList &steps) = 0;
    /// A callback that ends this step and enters the list it is given, as
    /// enter() then done(): for a branch chosen later (a choice). With `after` > 0
    /// the step ends that many seconds later, as after finishAfter(). Guarded like
    /// done(): only its first call counts, and none after an abort.
    using EnterFn = std::function<void(const StepList &steps, float after)>;
    virtual EnterFn enterOnDone() = 0;

    /// Whether the player has beaten the target in this session (D154). Never
    /// for a target that isn't tracked (not placed by a scene).
    virtual bool targetBeaten() const = 0;
    /// A callback that remembers the target as beaten, for the session; nothing
    /// for one that isn't tracked. Call it before this step ends: afterwards,
    /// and after an abort, it does nothing.
    using BeatenFn = std::function<void()>;
    virtual BeatenFn onTargetBeaten() = 0;

protected:
    ~StepContext() = default;
};

/// How each interaction step type runs, keyed by its C++ type (the data comes
/// from StepRegistry, D31): `add<TStep>(handler)`, `find(step)`,
/// `missing(StepRegistry::types())` (engine::TypeDispatcher).
/// InteractionDirector looks up the handler of each step it begins; a step
/// type without a handler is skipped with a warning.
class StepHandlers : public engine::TypeDispatcher<InteractionStep, StepStatus, StepContext &>
{
public:
    /// Dialogue through the presenter, Alert by publishing Alerted and then
    /// finishAfter, Battle through BattleDirector and then
    /// entering the outcome's branch, a win's once the last opponent isn't seen
    /// fainting any more (a leader of a team that lost is
    /// remembered as beaten first), Wait on finishAfter, GrantItem and
    /// TakeItem through InventoryService, Animation a logged no-op, If by
    /// entering a branch, Choice through the presenter and then entering the
    /// chosen branch.
    static StepHandlers withBuiltinSteps();
};

} // namespace pokemon_rpg
