#include "flappy/session/FlappySession.h"

#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/VelocityComponent.h"
#include "engine/ecs/systems/VelocityIntegrationSystem.h"
#include "engine/utility/Random.h"
#include "flappy/content/FlappyTuning.h"
#include "flappy/domain/ScoreService.h"
#include "flappy/ecs/Components.h"
#include "flappy/ecs/Systems.h"
#include "flappy/events/FlappyEvents.h"

namespace flappy
{
using engine::CollisionComponent;
using engine::EntityID;
using engine::EventBus;
using engine::FrameTime;
using engine::NullEntity;
using engine::PositionComponent;
using engine::Random;
using engine::RenderLayer;
using engine::RenderSystem;
using engine::Stage;
using engine::SystemScheduler;
using engine::VelocityComponent;
namespace VelocityIntegrationSystem = engine::VelocityIntegrationSystem;

namespace
{
    float groundOf(const FlappySessionCtx &ctx) { return ctx.playfield.height - ctx.tuning.groundHeight; }
}

void buildFlappySchedule(SystemScheduler<FlappySessionCtx> &s)
{
    // Everything is simulation, so everything runs per fixed step.
    // First: a press acts in the first step after it, and only once.
    s.add(Stage::FixedUpdate, "Flap", [](FlappySessionCtx &ctx, float)
    {
        FlapSystem::update(ctx.registry, ctx.bird, ctx.flapRequested, ctx.tuning.flapSpeed, ctx.events);
        ctx.flapRequested = false;
    });
    s.add(Stage::FixedUpdate, "Gravity", [](FlappySessionCtx &ctx, float dt)
          { GravitySystem::update(ctx.registry, ctx.tuning.gravity, ctx.tuning.maxFallSpeed, dt); });
    // Before spawning and moving: new and old pipes move at the same speed.
    s.add(Stage::FixedUpdate, "Scroll", [](FlappySessionCtx &ctx, float)
    {
        const auto *bird = ctx.registry.get<BirdComponent>(ctx.bird);
        ScrollSystem::update(ctx.registry, ctx.difficulty.scrollSpeed, !bird || !bird->alive);
    });
    s.add(Stage::FixedUpdate, "PipeSpawn", [](FlappySessionCtx &ctx, float dt)
    {
        const auto *bird = ctx.registry.get<BirdComponent>(ctx.bird);
        if (bird && bird->alive)
            PipeSpawnSystem::update(ctx.registry, ctx.random, ctx.tuning, ctx.playfield, ctx.difficulty.gap,
                                    ctx.difficulty.scrollSpeed, dt);
    });
    // The engine's movement, for the pipes (vx): Gravity has moved the bird already.
    s.add(Stage::FixedUpdate, "VelocityIntegration",
          [](FlappySessionCtx &ctx, float dt) { VelocityIntegrationSystem::update<BirdComponent>(ctx.registry, dt); });
    // Score before crash: a pipe passed in the step the bird crashes still counts.
    s.add(Stage::FixedUpdate, "Score",
          [](FlappySessionCtx &ctx, float) { ScoreSystem::update(ctx.registry, ctx.bird, ctx.events); });
    s.add(Stage::FixedUpdate, "Crash",
          [](FlappySessionCtx &ctx, float) { CrashSystem::update(ctx.registry, ctx.bird, groundOf(ctx), ctx.events); });
    s.add(Stage::FixedUpdate, "PipeCleanup", [](FlappySessionCtx &ctx, float) { PipeCleanupSystem::update(ctx.registry); });
}

FlappySession::FlappySession(const FlappyTuning &tuning, Playfield playfield, Random &random, EventBus &events,
                             ScoreService &score)
    : playfield_(playfield), score_(score), ctx_{registry_, tuning, playfield_, random, events, NullEntity}
{
    buildFlappySchedule(schedule_);
    // Facts → score commands. ScoreService ignores points outside a run.
    subs_.add(events.subscribe<PipePassed>([this](const PipePassed &) { score_.addPoint(); }));
    subs_.add(events.subscribe<BirdCrashed>([this](const BirdCrashed &) { score_.finishRun(); }));
    reset();
}

float FlappySession::groundY() const
{
    return groundOf(ctx_);
}

void FlappySession::reset()
{
    // clear() invalidates every EntityID: the bird id is set again below.
    registry_.clear();
    const FlappyTuning &t = ctx_.tuning;
    const float groundTop = groundY();

    // Sky and ground: static blocks.
    const EntityID sky = registry_.create();
    registry_.add<PositionComponent>(sky, playfield_.width * 0.5f, groundTop);
    registry_.add<ShapeComponent>(sky, ShapeComponent{playfield_.width, groundTop, t.sky, RenderLayer::Background, 0.f});

    const EntityID ground = registry_.create();
    registry_.add<PositionComponent>(ground, playfield_.width * 0.5f, playfield_.height);
    registry_.add<ShapeComponent>(ground,
                                  ShapeComponent{playfield_.width, t.groundHeight, t.ground, RenderLayer::Terrain, 1.f});

    // The bird starts in the middle of the open air.
    ctx_.bird = registry_.create();
    registry_.add<PositionComponent>(ctx_.bird, t.birdX, groundTop * 0.5f + t.birdSize * 0.5f);
    registry_.add<VelocityComponent>(ctx_.bird, 0.f, 0.f);
    registry_.add<CollisionComponent>(ctx_.bird, 0.f, 0.f, t.birdSize, t.birdSize);
    registry_.add<BirdComponent>(ctx_.bird);
    registry_.add<ShapeComponent>(ctx_.bird,
                                  ShapeComponent{t.birdSize, t.birdSize, t.bird, RenderLayer::Characters, 0.f});

    // A full spacing banked: the first pair spawns on the first step.
    const EntityID spawner = registry_.create();
    registry_.add<SpawnerComponent>(spawner, SpawnerComponent{t.pipeSpacing});

    ctx_.flapRequested = false;
    score_.startRun();
    ctx_.difficulty = difficultyFor(0, t);
}

void FlappySession::tick(const FrameTime &frameTime, bool flap)
{
    ctx_.flapRequested = ctx_.flapRequested || flap;
    ctx_.difficulty = difficultyFor(score_.score(), ctx_.tuning);
    schedule_.runFrame(ctx_, frameTime);
}

bool FlappySession::isOver() const
{
    const auto *bird = registry_.get<BirdComponent>(ctx_.bird);
    return !bird || !bird->alive;
}

void FlappySession::render(RenderSystem &renderSystem) const
{
    ShapeRenderSystem::submit(registry_, renderSystem);
}

} // namespace flappy
