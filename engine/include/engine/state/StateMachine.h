#pragma once

#include <algorithm>
#include <format>
#include <memory>
#include <utility>
#include <vector>

#include "engine/logging/Logger.h"
#include "engine/render/RenderSystem.h"
#include "engine/time/FrameTime.h"

namespace engine
{
// ---------------------------------------------------------------------------
// StateMachine — a stack of states with deferred push/pop/replace/remove.
//
// Stack operations are queued and applied at the end of update. A state may
// queue more operations from onEnter/onExit: they apply in the next round of
// the same update, up to kMaxPendingRounds rounds; anything still queued then
// waits for the next update (logged once as an error, it means a state keeps
// pushing from onEnter). clear() exits every state, top to bottom.
// ---------------------------------------------------------------------------
template <typename State>
class StateMachine
{
public:
    static constexpr int kMaxPendingRounds = 8;

    void push(std::unique_ptr<State> state)
    {
        pending_.push_back(
            {Operation::Push, std::move(state)});
    }

    void pop()
    {
        pending_.push_back(
            {Operation::Pop, nullptr});
    }

    void replace(std::unique_ptr<State> state)
    {
        pending_.push_back(
            {Operation::Replace, std::move(state)});
    }

    // Puts `state` in the place of `which`, wherever that is in the stack: onExit of
    // the old one, then onEnter of the new one. The states above stay and aren't
    // told. If `which` isn't there when the operation is applied, `state` is
    // destroyed without having been entered. `which` is only compared, never
    // dereferenced.
    void replace(const State *which, std::unique_ptr<State> state)
    {
        pending_.push_back(
            {Operation::ReplaceAt, std::move(state), which});
    }

    // Takes `state` off wherever it is in the stack, with its onExit; nothing
    // if it isn't there when the operation is applied. The states above it stay
    // and aren't told. Unlike pop, it can't hit a state pushed in the meantime.
    // `state` is only compared, never dereferenced.
    void remove(const State *state)
    {
        pending_.push_back(
            {Operation::Remove, nullptr, state});
    }

    void update(const FrameTime &frameTime)
    {
        bool blocked = false;
        bool stilled = false; // the answer of the state that blocks
        for (auto it = states_.rbegin(); it != states_.rend(); ++it)
        {
            if (blocked)
            {
                (*it)->updateBlocked(frameTime, stilled);
                continue;
            }
            (*it)->update(frameTime);
            blocked = (*it)->blocksUpdateBelow();
            stilled = blocked && (*it)->stillsBelow();
        }

        applyPendingOperations();
    }

    State *top() const
    {
        return states_.empty() ? nullptr : states_.back().get();
    }

    void render(RenderSystem &renderSystem, const FrameTime &frameTime)
    {
        std::vector<State *> toRender;

        for (auto it = states_.rbegin(); it != states_.rend(); ++it)
        {
            toRender.push_back(it->get());
            if ((*it)->blocksRenderBelow())
                break;
        }

        renderSystem.beginFrame();

        for (auto it = toRender.rbegin(); it != toRender.rend(); ++it)
        {
            (*it)->render(renderSystem, frameTime);
        }

        renderSystem.endFrame();
    }

    template <typename Getter>
    auto findFirst(Getter &&getter) const -> decltype(getter(std::declval<State *>()))
    {
        for (auto it = states_.rbegin(); it != states_.rend(); ++it)
        {
            if (auto result = getter(it->get()))
                return result;
        }
        return decltype(getter(std::declval<State *>())){};
    }

    bool empty() const
    {
        return states_.empty();
    }

    // Shutdown: onExit on each state from the top down, each destroyed right
    // after its onExit, so a state's onExit can still rely on the states below
    // it. Queued operations are discarded: a queued state was never entered,
    // so it gets neither onEnter nor onExit. Operations queued from onExit
    // during clear are discarded too.
    void clear()
    {
        pending_.clear();
        while (!states_.empty())
        {
            states_.back()->onExit();
            states_.pop_back();
        }
        if (!pending_.empty())
        {
            LOG_DEBUG(std::format("StateMachine::Clear: dropped {} operation(s) queued during OnExit", pending_.size()));
            pending_.clear();
        }
    }

private:
    enum class Operation
    {
        Push,
        Pop,
        Replace,
        ReplaceAt,
        Remove
    };

    struct PendingOperation
    {
        Operation operation;
        std::unique_ptr<State> state;  // Push, Replace, ReplaceAt
        const State *target = nullptr; // ReplaceAt, Remove
    };

    void applyPendingOperations()
    {
        // Swap the queue out before applying it: onEnter/onExit may queue more
        // operations, which must not grow the vector being iterated.
        for (int round = 0; round < kMaxPendingRounds && !pending_.empty(); ++round)
        {
            std::vector<PendingOperation> ops;
            ops.swap(pending_);
            for (auto &op : ops)
                apply(op);
        }

        if (!pending_.empty() && !roundCapWarned_)
        {
            roundCapWarned_ = true;
            LOG_ERROR(std::format("StateMachine: {} stack operation(s) still queued after {} rounds; "
                                  "deferring them to the next Update (a state keeps pushing from OnEnter/OnExit?)",
                                  pending_.size(), kMaxPendingRounds));
        }
    }

    void apply(PendingOperation &op)
    {
        switch (op.operation)
        {
        case Operation::Push:
            states_.push_back(std::move(op.state));
            states_.back()->onEnter();
            break;

        case Operation::Pop:
            if (!states_.empty())
            {
                states_.back()->onExit();
                states_.pop_back();
            }
            break;

        case Operation::Replace:
            if (!states_.empty())
            {
                states_.back()->onExit();
                states_.pop_back();
            }
            states_.push_back(std::move(op.state));
            states_.back()->onEnter();
            break;

        case Operation::ReplaceAt:
        {
            const auto it = std::ranges::find(states_, op.target, &std::unique_ptr<State>::get);
            if (it == states_.end())
                break;
            (*it)->onExit(); // can only queue operations, as onEnter below, so `it` stays valid
            // The new one is in the stack before the old one is destroyed, so the
            // old one's destructor finds no null entry in states_.
            std::unique_ptr<State> replaced = std::exchange(*it, std::move(op.state));
            replaced.reset();
            (*it)->onEnter();
            break;
        }

        case Operation::Remove:
        {
            const auto it = std::ranges::find(states_, op.target, &std::unique_ptr<State>::get);
            if (it == states_.end())
                break;
            (*it)->onExit(); // can only queue operations, so `it` stays valid
            // Out of the stack before it is destroyed: erase alone would run its
            // destructor with a null entry still in states_.
            const std::unique_ptr<State> removed = std::move(*it);
            states_.erase(it);
            break;
        }
        }
    }

    std::vector<std::unique_ptr<State>> states_;
    std::vector<PendingOperation> pending_;
    bool roundCapWarned_ = false;
};

} // namespace engine
