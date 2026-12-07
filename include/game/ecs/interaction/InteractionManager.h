#pragma once

#include "game/assets/AssetPaths.h"
#include "game/assets/metadata/InteractionAssetMetadata.h"
#include "game/state/DialogueState.h"
#include "game/state/StateFactory.h"
#include "game/events/GameEvents.h"
#include "engine/input/InputManager.h"
#include "game/ui/UIFont.h"
#include "engine/logging/Logger.h"
#include "game/core/GameContext.h"
#include "game/ecs/inventory/ItemGrant.h"

#include <vector>

// Runs one interaction script at a time. Subscribes to InteractionRequested,
// DialogueFinished and BattleFinished on the game's EventBus, so a script
// advances in the frame its dialogue finishes, whichever state is on top.
// MapLoaded aborts the active script: its actor id died with the old map.
// The subscriptions are members (they capture `this`) and end with it.
class InteractionManager
{
public:
    // grantItem runs GrantItem steps (InventoryService::grant, see ItemGrant.h).
    InteractionManager(GameContext ctx, ItemGrantFn grantItem)
        : ctx_(ctx), grantItem_(std::move(grantItem))
    {
        subs_.push_back(ctx_.events.subscribe<InteractionRequested>(
            [this](const InteractionRequested &e) { HandleRequested(e); }));
        subs_.push_back(ctx_.events.subscribe<DialogueFinished>(
            [this](const DialogueFinished &e) { HandleDialogueFinished(e); }));
        subs_.push_back(ctx_.events.subscribe<BattleFinished>(
            [this](const BattleFinished &e) { HandleBattleFinished(e); }));
        subs_.push_back(ctx_.events.subscribe<MapLoaded>(
            [this](const MapLoaded &e) { HandleMapLoaded(e); }));
    }

    // The subscriptions capture `this`.
    InteractionManager(const InteractionManager &) = delete;
    InteractionManager &operator=(const InteractionManager &) = delete;

    void HandleRequested(const InteractionRequested &e)
    {
        if (active_)
            return; // ignore re-triggers mid-interaction
        active_ = ctx_.engine.assets.find<InteractionAssetMetadata>(e.interactionId);
        LOG_TRACE("findInteraction(" + e.interactionId + ") -> " + (active_ ? "FOUND, steps=" + std::to_string(active_->steps.size()) : "NULLPTR"));
        if (!active_ || active_->steps.empty())
        {
            active_ = nullptr;
            return;
        }
        actor_ = e.actor;
        stepIndex_ = 0;
        RunStep(active_->steps[stepIndex_]);
    }

    void HandleDialogueFinished(const DialogueFinished &)
    {
        if (waitingOnState_)
            Advance();
    }
    void HandleBattleFinished(const BattleFinished &)
    {
        if (waitingOnState_)
            Advance();
    }

    // Drops the active script and every id it held. A dialogue it already
    // pushed stays open; its DialogueFinished is then ignored.
    void HandleMapLoaded(const MapLoaded &)
    {
        if (active_)
            LOG_DEBUG("InteractionManager: map changed, aborting '" + active_->name + "'");
        active_ = nullptr;
        actor_ = EntityID{};
        stepIndex_ = 0;
        waitingOnState_ = false;
    }

    bool isRunning() const { return active_ != nullptr; }

    void Update()
    {
        if (!active_ || waitingOnState_)
            return;
        const auto &step = active_->steps[stepIndex_];
        if (step.type == InteractionStepType::Wait && ctx_.engine.clock.TotalTime() - waitStart_ >= step.waitSeconds)
        {
            Advance();
        }
    }

private:
    GameContext ctx_;
    ItemGrantFn grantItem_;
    EntityID actor_{};
    const InteractionAssetMetadata *active_ = nullptr;

    std::size_t stepIndex_ = 0;
    double waitStart_ = 0.0;
    bool waitingOnState_ = false;
    std::vector<Subscription> subs_; // last: released first, before the state they reach

    void Advance()
    {
        waitingOnState_ = false;
        ++stepIndex_;
        if (!active_ || stepIndex_ >= active_->steps.size())
        {
            active_ = nullptr;
            return;
        }
        RunStep(active_->steps[stepIndex_]);
    }

    void RunStep(const InteractionStepData &step)
    {
        LOG_TRACE("RunStep type=" + std::to_string(static_cast<int>(step.type)) + " stepIndex=" + std::to_string(stepIndex_));
        switch (step.type)
        {
        case InteractionStepType::Dialogue:
            ctx_.engine.states.Push(StateFactory::MakeDialogue(ctx_, step.text));
            waitingOnState_ = true;
            break;
        case InteractionStepType::Animation:
            // TODO: needs AnimationSystem access for a one-shot clip
            Advance();
            break;
        case InteractionStepType::Battle:
            // TODO: BattleState doesn't exist. Stub fires BattleFinished
            // immediately so the pipeline is provably wired end-to-end.
            ctx_.events.publish(BattleFinished{});
            waitingOnState_ = true;
            break;
        case InteractionStepType::Wait:
            waitStart_ = ctx_.engine.clock.TotalTime();
            break;
        case InteractionStepType::GrantItem:
        {
            // The grant publishes the ItemGranted fact itself.
            if (!grantItem_(actor_, step.itemId, step.quantity))
                LOG_WARNING("InteractionManager: GrantItem '" + step.itemId + "' was refused");
            Advance();
            break;
        }
        }
    }
};