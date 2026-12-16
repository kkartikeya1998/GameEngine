#pragma once

#include <concepts>
#include <functional>
#include <typeindex>
#include <typeinfo>
#include <unordered_map>
#include <utility>

#include "engine/ecs/EntityID.h"
#include "pokemon_rpg/content/metadata/InteractionSteps.h"
#include "pokemon_rpg/domain/interaction/IInteractionPresenter.h"

namespace pokemon_rpg
{
class BattleDirector;
class InventoryService;

// What a step handler returns from begin: Done moves on to the next step at
// once; Running waits until the step's done() callback runs or its
// finishAfter() time has passed. A Running step that arranges neither waits
// until the script is aborted.
enum class StepStatus
{
    Done,
    Running,
};

// What a step handler may use while it begins its step. Implemented by
// InteractionDirector; valid only during the handler call (the callbacks from
// done() and enterOnDone() may be kept and called later, once).
class StepContext
{
public:
    virtual engine::EntityID actor() const = 0; // who started the interaction (the player)
    // What the interaction is about: the entity whose option was run (the
    // user itself for an item's script). May have died since it started.
    virtual engine::EntityID target() const = 0;
    virtual InventoryService &inventory() = 0;
    virtual BattleDirector &battles() = 0;
    virtual IInteractionPresenter &presenter() = 0;
    // A callback that finishes this step. It may run before the handler
    // returns, later, or never (an aborted script's callback does nothing).
    virtual IInteractionPresenter::DoneFn done() = 0;
    // Finishes this step after `seconds` of update() time (gameplay time).
    virtual void finishAfter(float seconds) = 0;

    // Runs `steps` once this step ends, then the steps after this one (D46):
    // a branch. At most one list per step; a later call replaces it. `steps`
    // must outlive the script: a list inside the step's own data does (the
    // asset database is immutable).
    virtual void enter(const StepList &steps) = 0;
    // A callback that ends this step and enters the list it is given, as
    // enter() then done(): for a branch chosen later (a choice). Guarded like
    // done(): only its first call counts, and none after an abort.
    using EnterFn = std::function<void(const StepList &steps)>;
    virtual EnterFn enterOnDone() = 0;

protected:
    ~StepContext() = default;
};

// ---------------------------------------------------------------------------
// StepHandlers — how each interaction step type runs, keyed by its C++ type
// (the data comes from StepRegistry, D31). InteractionDirector looks up the
// handler of each step it begins; a step type without a handler is skipped
// with a warning.
// ---------------------------------------------------------------------------
class StepHandlers
{
public:
    template <typename TStep>
    using Handler = std::function<StepStatus(const TStep &step, StepContext &ctx)>;
    using AnyHandler = std::function<StepStatus(const InteractionStep &step, StepContext &ctx)>;

    // Sets the handler of TStep, replacing any earlier one.
    template <typename TStep>
        requires std::derived_from<TStep, InteractionStep>
    void add(Handler<TStep> handler)
    {
        handlers_[std::type_index(typeid(TStep))] =
            [handler = std::move(handler)](const InteractionStep &step, StepContext &ctx)
        { return handler(static_cast<const TStep &>(step), ctx); }; // looked up by typeid(step)
    }

    // The handler for step's dynamic type, or nullptr.
    const AnyHandler *find(const InteractionStep &step) const
    {
        const auto it = handlers_.find(std::type_index(typeid(step)));
        return it == handlers_.end() ? nullptr : &it->second;
    }

    // Dialogue through the presenter, Battle through BattleDirector and then
    // entering the outcome's branch, Wait on finishAfter, GrantItem and
    // TakeItem through InventoryService, Animation a logged no-op, If by
    // entering a branch, Choice through the presenter and then entering the
    // chosen branch.
    static StepHandlers withBuiltinSteps();

private:
    std::unordered_map<std::type_index, AnyHandler> handlers_;
};

} // namespace pokemon_rpg
