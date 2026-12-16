#pragma once

#include <format>
#include <memory>
#include <vector>

#include "engine/logging/Logger.h"
#include "engine/render/RenderSystem.h"
#include "engine/time/FrameTime.h"

namespace engine
{
// ---------------------------------------------------------------------------
// StateMachine — a stack of states with deferred Push/Pop/Replace.
//
// Stack operations are queued and applied at the end of Update. A state may
// queue more operations from OnEnter/OnExit: they apply in the next round of
// the same Update, up to kMaxPendingRounds rounds; anything still queued then
// waits for the next Update (logged once as an error, it means a state keeps
// pushing from OnEnter). Clear() exits every state, top to bottom.
// ---------------------------------------------------------------------------
template <typename State>
class StateMachine
{
public:
    static constexpr int kMaxPendingRounds = 8;

    void Push(std::unique_ptr<State> state)
    {
        pending_.push_back(
            {Operation::Push, std::move(state)});
    }

    void Pop()
    {
        pending_.push_back(
            {Operation::Pop, nullptr});
    }

    void Replace(std::unique_ptr<State> state)
    {
        pending_.push_back(
            {Operation::Replace, std::move(state)});
    }

    void Update(const FrameTime &frameTime)
    {
        for (auto it = states_.rbegin(); it != states_.rend(); ++it)
        {
            (*it)->Update(frameTime);

            if ((*it)->BlocksUpdateBelow())
                break;
        }

        ApplyPendingOperations();
    }

    State *Top() const
    {
        return states_.empty() ? nullptr : states_.back().get();
    }

    void Render(RenderSystem &renderSystem, const FrameTime &frameTime)
    {
        std::vector<State *> toRender;

        for (auto it = states_.rbegin(); it != states_.rend(); ++it)
        {
            toRender.push_back(it->get());
            if ((*it)->BlocksRenderBelow())
                break;
        }

        renderSystem.beginFrame();

        for (auto it = toRender.rbegin(); it != toRender.rend(); ++it)
        {
            (*it)->Render(renderSystem, frameTime);
        }

        renderSystem.endFrame();
    }

    template <typename Getter>
    auto FindFirst(Getter &&getter) const -> decltype(getter(std::declval<State *>()))
    {
        for (auto it = states_.rbegin(); it != states_.rend(); ++it)
        {
            if (auto result = getter(it->get()))
                return result;
        }
        return decltype(getter(std::declval<State *>())){};
    }

    bool Empty() const
    {
        return states_.empty();
    }

    // Shutdown: OnExit on each state from the top down, each destroyed right
    // after its OnExit, so a state's OnExit can still rely on the states below
    // it. Queued operations are discarded: a queued state was never entered,
    // so it gets neither OnEnter nor OnExit. Operations queued from OnExit
    // during Clear are discarded too.
    void Clear()
    {
        pending_.clear();
        while (!states_.empty())
        {
            states_.back()->OnExit();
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
        Replace
    };

    struct PendingOperation
    {
        Operation operation;
        std::unique_ptr<State> state;
    };

    void ApplyPendingOperations()
    {
        // Swap the queue out before applying it: OnEnter/OnExit may queue more
        // operations, which must not grow the vector being iterated.
        for (int round = 0; round < kMaxPendingRounds && !pending_.empty(); ++round)
        {
            std::vector<PendingOperation> ops;
            ops.swap(pending_);
            for (auto &op : ops)
                Apply(op);
        }

        if (!pending_.empty() && !roundCapWarned_)
        {
            roundCapWarned_ = true;
            LOG_ERROR(std::format("StateMachine: {} stack operation(s) still queued after {} rounds; "
                                  "deferring them to the next Update (a state keeps pushing from OnEnter/OnExit?)",
                                  pending_.size(), kMaxPendingRounds));
        }
    }

    void Apply(PendingOperation &op)
    {
        switch (op.operation)
        {
        case Operation::Push:
            states_.push_back(std::move(op.state));
            states_.back()->OnEnter();
            break;

        case Operation::Pop:
            if (!states_.empty())
            {
                states_.back()->OnExit();
                states_.pop_back();
            }
            break;

        case Operation::Replace:
            if (!states_.empty())
            {
                states_.back()->OnExit();
                states_.pop_back();
            }
            states_.push_back(std::move(op.state));
            states_.back()->OnEnter();
            break;
        }
    }

    std::vector<std::unique_ptr<State>> states_;
    std::vector<PendingOperation> pending_;
    bool roundCapWarned_ = false;
};

} // namespace engine
