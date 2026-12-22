#pragma once

#include <optional>

#include "engine/ecs/Registry.h"
#include "flappy/core/FlappyConfig.h"
#include "flappy/events/FlappyEvents.h"

namespace engine { class EventBus; }
namespace engine { class Random; }
namespace engine { class RenderSystem; }

namespace flappy
{
struct FlappyTuning;

// ---------------------------------------------------------------------------
// Flappy's systems: free functions over the Registry with every input passed
// in (no state, no files, no std::rand). GravitySystem moves the bird, the
// engine's VelocityIntegrationSystem the pipes. FlappySession schedules them.
// ---------------------------------------------------------------------------

namespace FlapSystem
{
    // If `flap` and the bird is alive: sets its vy to -flapSpeed and
    // publishes Flapped. Returns whether it flapped.
    bool update(engine::Registry &registry, engine::EntityID bird, bool flap, float flapSpeed, engine::EventBus &events);
}

namespace GravitySystem
{
    // Moves every live bird up or down by the engine's law of falling
    // (Ballistics::step), its fall clamped to maxFallSpeed.
    void update(engine::Registry &registry, float gravity, float maxFallSpeed, float dt);
}

namespace ScrollSystem
{
    // Sets every pipe's vx to -speed, so all pipes move together when the
    // speed changes. Stops them (vx = 0) when `stopped`.
    void update(engine::Registry &registry, float speed, bool stopped);
}

namespace PipeSpawnSystem
{
    // Spawns one pipe pair (top + bottom entities) at x = playfield right edge
    // + half a pipe whenever the spawner has scrolled pipeSpacing pixels.
    // The gap's centre is random, at least gapMargin from ceiling and ground.
    // Returns the number of pairs spawned.
    int update(engine::Registry &registry, engine::Random &random, const FlappyTuning &tuning, const Playfield &playfield,
               float gap, float speed, float dt);

    // Spawns a pair with the gap centred at gapCentre (what update() calls).
    void spawnPair(engine::Registry &registry, const FlappyTuning &tuning, const Playfield &playfield, float gap,
                   float gapCentre);
}

namespace PipeCleanupSystem
{
    // Destroys pipes whose right edge has left the screen (x < 0). Returns
    // the number destroyed.
    int update(engine::Registry &registry);
}

namespace ScoreSystem
{
    // A live bird whose centre is past a bottom pipe's right edge scores that
    // pair once: marks it scored and publishes PipePassed.
    int update(engine::Registry &registry, engine::EntityID bird, engine::EventBus &events);
}

namespace CrashSystem
{
    // What the live bird hits this step, if anything: a pipe, the ground
    // (bottom edge at or below groundY) or the ceiling (top edge above 0).
    std::optional<CrashCause> detect(const engine::Registry &registry, engine::EntityID bird, float groundY);

    // detect(), and on a hit: marks the bird dead, stops it and publishes
    // BirdCrashed. Does nothing once the bird is dead.
    void update(engine::Registry &registry, engine::EntityID bird, float groundY, engine::EventBus &events);
}

namespace ShapeRenderSystem
{
    // Submits every Position + Shape entity as a world-space rect.
    void submit(const engine::Registry &registry, engine::RenderSystem &renderSystem);
}

} // namespace flappy
