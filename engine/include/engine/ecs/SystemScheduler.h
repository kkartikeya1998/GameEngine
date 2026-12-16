#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "engine/time/FrameTime.h"
#include "engine/utility/Assert.h"

namespace engine
{
// ---------------------------------------------------------------------------
// SystemScheduler — a named, staged system order (ARCHITECTURE §4.2).
//
// Systems are registered once, each in a stage, and run in insertion order
// within that stage. runFrame runs the stages in enum order:
//
//   Input         once, dt = ft.dt
//   FixedUpdate   ft.fixedSteps times, dt = ft.fixedDt (not at all for 0 steps)
//   Update        once, dt = ft.dt
//   PostUpdate    once, dt = ft.dt
//   Presentation  once, dt = ft.dt
//
// `Ctx` is whatever the owner hands every system (e.g. a session context with
// the registry and services). The scheduler stores no state between frames
// besides the table, so the same instance can be run against any Ctx.
//
// The table is fixed while a frame runs: add() from inside a system asserts.
// ---------------------------------------------------------------------------
enum class Stage : uint8_t
{
    Input,
    FixedUpdate,
    Update,
    PostUpdate,
    Presentation,
};

inline constexpr std::size_t kStageCount = 5;
static_assert(static_cast<std::size_t>(Stage::Presentation) + 1 == kStageCount, "kStageCount must match Stage");

constexpr std::string_view stageName(Stage stage)
{
    switch (stage)
    {
    case Stage::Input:        return "Input";
    case Stage::FixedUpdate:  return "FixedUpdate";
    case Stage::Update:       return "Update";
    case Stage::PostUpdate:   return "PostUpdate";
    case Stage::Presentation: return "Presentation";
    }
    return "?";
}

template <class Ctx>
class SystemScheduler
{
public:
    using Fn = std::function<void(Ctx &, float dt)>;

    // Appends `fn` to `stage`. Names are for logs, docs and tests: they must
    // be non-empty and unique across all stages.
    void add(Stage stage, std::string name, Fn fn)
    {
        ENGINE_ASSERT_MSG(!running_, "SystemScheduler::add called while a frame is running");
        ENGINE_ASSERT_MSG(static_cast<std::size_t>(stage) < kStageCount, "SystemScheduler::add: invalid stage");
        ENGINE_ASSERT_MSG(!name.empty(), "SystemScheduler::add: empty system name");
        ENGINE_ASSERT_MSG(static_cast<bool>(fn), "SystemScheduler::add: empty function");
        ENGINE_ASSERT_MSG(!contains(name), "SystemScheduler::add: duplicate system name");
        stages_[index(stage)].push_back(Entry{std::move(name), std::move(fn)});
    }

    void runFrame(Ctx &ctx, const FrameTime &frameTime)
    {
        ENGINE_ASSERT_MSG(!running_, "SystemScheduler::runFrame is not re-entrant");
        RunningGuard guard(running_); // cleared even if a system throws

        const auto dt = static_cast<float>(frameTime.dt);
        const auto fixedDt = static_cast<float>(frameTime.fixedDt);

        runStage(Stage::Input, ctx, dt);
        for (int step = 0; step < frameTime.fixedSteps; ++step)
            runStage(Stage::FixedUpdate, ctx, fixedDt);
        runStage(Stage::Update, ctx, dt);
        runStage(Stage::PostUpdate, ctx, dt);
        runStage(Stage::Presentation, ctx, dt);
    }

    // The names in `stage`, in run order. The views stay valid until the next add().
    std::vector<std::string_view> order(Stage stage) const
    {
        std::vector<std::string_view> names;
        for (const Entry &entry : stages_[index(stage)])
            names.emplace_back(entry.name);
        return names;
    }

    std::size_t size() const
    {
        std::size_t total = 0;
        for (const auto &entries : stages_)
            total += entries.size();
        return total;
    }

private:
    struct Entry
    {
        std::string name;
        Fn fn;
    };

    struct RunningGuard
    {
        explicit RunningGuard(bool &flag) : flag_(flag) { flag_ = true; }
        ~RunningGuard() { flag_ = false; }
        RunningGuard(const RunningGuard &) = delete;
        RunningGuard &operator=(const RunningGuard &) = delete;
        bool &flag_; // the scheduler's own member; the guard lives inside runFrame
    };

    static std::size_t index(Stage stage) { return static_cast<std::size_t>(stage); }

    bool contains(std::string_view name) const
    {
        for (const auto &entries : stages_)
            for (const Entry &entry : entries)
                if (entry.name == name)
                    return true;
        return false;
    }

    void runStage(Stage stage, Ctx &ctx, float dt)
    {
        for (Entry &entry : stages_[index(stage)])
            entry.fn(ctx, dt);
    }

    std::array<std::vector<Entry>, kStageCount> stages_;
    bool running_ = false;
};

} // namespace engine
