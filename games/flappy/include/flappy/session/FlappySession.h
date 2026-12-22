#pragma once

#include <vector>

#include "engine/ecs/Registry.h"
#include "engine/ecs/SystemScheduler.h"
#include "engine/events/EventBus.h"
#include "engine/events/SubscriptionSet.h"
#include "engine/time/FrameTime.h"
#include "flappy/core/FlappyConfig.h"
#include "flappy/domain/Difficulty.h"

namespace engine { class Random; }
namespace engine { class RenderSystem; }

namespace flappy
{
class ScoreService;
struct FlappyTuning;

// What every scheduled system receives. References point at objects the app
// owns (FlappyGame), which outlive every state and so every session.
struct FlappySessionCtx
{
    engine::Registry &registry;          // the session's own member
    const FlappyTuning &tuning;  // in the AssetDatabase, immutable after finalize
    const Playfield &playfield;  // the session's own member
    engine::Random &random;      // owned by FlappyGame
    engine::EventBus &events;            // owned by FlappyGame
    engine::EntityID bird;
    bool flapRequested = false;  // set by tick(), consumed by the first fixed step
    Difficulty difficulty;       // from the score, refreshed every tick
};

// ---------------------------------------------------------------------------
// FlappySession — one round of play: the world (Registry), the system order
// (SystemScheduler) and the subscriptions that turn facts into score changes.
// Owned by PlayState. reset() starts a new round in the same session.
//
// Simulation runs in fixed steps (FlappySchedule.cpp): flap, gravity, scroll,
// spawn, move the pipes (the engine's VelocityIntegrationSystem; gravity has
// moved the bird), score, crash, cleanup. Score changes arrive through the
// EventBus, so they are visible after the bus is dispatched (end of frame).
// ---------------------------------------------------------------------------
class FlappySession
{
public:
    // Every reference must outlive the session (see FlappySessionCtx).
    FlappySession(const FlappyTuning &tuning, Playfield playfield, engine::Random &random, engine::EventBus &events,
                  ScoreService &score);

    FlappySession(const FlappySession &) = delete;
    FlappySession &operator=(const FlappySession &) = delete;

    // Clears the world, spawns the bird, ground and pipe spawner, starts a run.
    void reset();
    // Runs one frame of the schedule. `flap` is this frame's flap press; it
    // acts in the first fixed step (kept for the next frame if there is none).
    void tick(const engine::FrameTime &frameTime, bool flap);
    // The bird has crashed.
    bool isOver() const;

    void render(engine::RenderSystem &renderSystem) const;

    const engine::Registry &registry() const { return registry_; }
    engine::Registry &registry() { return registry_; }
    engine::EntityID bird() const { return ctx_.bird; }
    const Playfield &playfield() const { return playfield_; }
    float groundY() const;
    const engine::SystemScheduler<FlappySessionCtx> &schedule() const { return schedule_; }

private:
    engine::Registry registry_;
    Playfield playfield_;
    ScoreService &score_; // owned by FlappyGame
    FlappySessionCtx ctx_; // after registry_ and playfield_: refers to them
    engine::SystemScheduler<FlappySessionCtx> schedule_;
    engine::SubscriptionSet subs_;
};

// Registers Flappy's systems in run order. The only place the order is written.
void buildFlappySchedule(engine::SystemScheduler<FlappySessionCtx> &schedule);

} // namespace flappy
