#include "flappy/ecs/Systems.h"

#include <algorithm>

#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/VelocityComponent.h"
#include "engine/events/EventBus.h"
#include "engine/math/AABB.h"
#include "engine/physics/Ballistics.h"
#include "engine/physics/Boxes.h"
#include "engine/render/RenderSystem.h"
#include "engine/utility/Random.h"
#include "flappy/content/FlappyTuning.h"
#include "flappy/ecs/Components.h"

namespace flappy
{
using engine::AABB;
using engine::CollisionComponent;
using engine::EntityID;
using engine::EventBus;
using engine::PositionComponent;
using engine::Random;
using engine::Registry;
using engine::RenderLayer;
using engine::RenderSystem;
using engine::VelocityComponent;
namespace Ballistics = engine::Ballistics;
namespace Boxes = engine::Boxes;

namespace
{
    BirdComponent *liveBird(Registry &registry, EntityID bird)
    {
        auto *state = registry.get<BirdComponent>(bird);
        return state && state->alive ? state : nullptr;
    }
}

bool FlapSystem::update(Registry &registry, EntityID bird, bool flap, float flapSpeed, EventBus &events)
{
    if (!flap || !liveBird(registry, bird))
        return false;
    auto *vel = registry.get<VelocityComponent>(bird);
    if (!vel)
        return false;
    vel->vy = -flapSpeed;
    events.publish(Flapped{});
    return true;
}

void GravitySystem::update(Registry &registry, float gravity, float maxFallSpeed, float dt)
{
    registry.each<BirdComponent, PositionComponent, VelocityComponent>(
        [=](EntityID, const BirdComponent &bird, PositionComponent &pos, VelocityComponent &vel)
    {
        if (!bird.alive)
            return; // a crashed bird stays where it hit
        // y points down, a Fall's height and speed up.
        const Ballistics::Fall next = Ballistics::step({-pos.y, -vel.vy}, gravity, maxFallSpeed, dt);
        pos.y = -next.height;
        vel.vy = -next.speed;
    });
}

void ScrollSystem::update(Registry &registry, float speed, bool stopped)
{
    const float vx = stopped ? 0.f : -speed;
    registry.each<PipeComponent, VelocityComponent>([vx](EntityID, const PipeComponent &, VelocityComponent &vel)
    {
        vel.vx = vx;
    });
}

void PipeSpawnSystem::spawnPair(Registry &registry, const FlappyTuning &tuning, const Playfield &playfield,
                                float gap, float gapCentre)
{
    const float x = playfield.width + tuning.pipeWidth * 0.5f;
    const float groundY = playfield.height - tuning.groundHeight;
    const float gapTop = gapCentre - gap * 0.5f;
    const float gapBottom = gapCentre + gap * 0.5f;

    // Top pipe: from the ceiling down to the gap (its bottom edge is gapTop).
    // Bottom pipe: from the gap down to the ground.
    const struct
    {
        bool top;
        float bottomY;
        float height;
    } pipes[] = {{true, gapTop, gapTop}, {false, groundY, groundY - gapBottom}};

    for (const auto &p : pipes)
    {
        const EntityID id = registry.create();
        registry.add<PositionComponent>(id, x, p.bottomY);
        registry.add<VelocityComponent>(id, 0.f, 0.f);
        registry.add<CollisionComponent>(id, 0.f, 0.f, tuning.pipeWidth, p.height);
        registry.add<PipeComponent>(id, PipeComponent{p.top, false});
        registry.add<ShapeComponent>(id, ShapeComponent{tuning.pipeWidth, p.height, tuning.pipe,
                                                        RenderLayer::Terrain, 0.f});
    }
}

int PipeSpawnSystem::update(Registry &registry, Random &random, const FlappyTuning &tuning,
                            const Playfield &playfield, float gap, float speed, float dt)
{
    // Spawning adds to the pools a loop would walk, so read the spawners first.
    int spawned = 0;
    for (EntityID id : registry.collect<SpawnerComponent>())
    {
        auto *spawner = registry.get<SpawnerComponent>(id);
        spawner->distance += speed * dt;
        int due = 0;
        while (spawner->distance >= tuning.pipeSpacing)
        {
            spawner->distance -= tuning.pipeSpacing;
            ++due;
        }
        // spawner is not touched after this: spawnPair adds to other pools only.
        const float groundY = playfield.height - tuning.groundHeight;
        const float lo = tuning.gapMargin + gap * 0.5f;
        const float hi = groundY - tuning.gapMargin - gap * 0.5f;
        for (int i = 0; i < due; ++i)
        {
            spawnPair(registry, tuning, playfield, gap, random.uniform(lo, std::max(lo, hi)));
            ++spawned;
        }
    }
    return spawned;
}

int PipeCleanupSystem::update(Registry &registry)
{
    int destroyed = 0;
    for (EntityID id : registry.collect<PipeComponent, PositionComponent, CollisionComponent>())
    {
        const auto *pos = registry.get<PositionComponent>(id);
        const auto *col = registry.get<CollisionComponent>(id);
        if (pos->x + col->width * 0.5f < 0.f)
        {
            registry.destroy(id);
            ++destroyed;
        }
    }
    return destroyed;
}

int ScoreSystem::update(Registry &registry, EntityID bird, EventBus &events)
{
    if (!liveBird(registry, bird))
        return 0;
    const auto *birdPos = registry.get<PositionComponent>(bird);
    if (!birdPos)
        return 0;
    const float birdX = birdPos->x;

    int passed = 0;
    registry.each<PipeComponent, PositionComponent, CollisionComponent>(
        [&](EntityID, PipeComponent &pipe, const PositionComponent &pos, const CollisionComponent &col)
    {
        if (pipe.top || pipe.scored || birdX <= pos.x + col.width * 0.5f)
            return;
        pipe.scored = true;
        events.publish(PipePassed{});
        ++passed;
    });
    return passed;
}

std::optional<CrashCause> CrashSystem::detect(const Registry &registry, EntityID bird, float groundY)
{
    const auto *state = registry.get<BirdComponent>(bird);
    const std::optional<AABB> box = Boxes::boxOf(registry, bird);
    if (!state || !state->alive || !box)
        return std::nullopt;

    if (box->y + box->height >= groundY)
        return CrashCause::Ground;
    if (box->y < 0.f)
        return CrashCause::Ceiling;

    std::optional<CrashCause> hit;
    registry.each<PipeComponent>([&](EntityID id, const PipeComponent &)
    {
        if (hit)
            return;
        if (const std::optional<AABB> pipeBox = Boxes::boxOf(registry, id); pipeBox && box->intersects(*pipeBox))
            hit = CrashCause::Pipe;
    });
    return hit;
}

void CrashSystem::update(Registry &registry, EntityID bird, float groundY, EventBus &events)
{
    const std::optional<CrashCause> cause = detect(registry, bird, groundY);
    if (!cause)
        return;
    registry.get<BirdComponent>(bird)->alive = false;
    if (auto *vel = registry.get<VelocityComponent>(bird))
        *vel = VelocityComponent{};
    events.publish(BirdCrashed{*cause});
}

void ShapeRenderSystem::submit(const Registry &registry, RenderSystem &renderSystem)
{
    registry.each<PositionComponent, ShapeComponent>(
        [&renderSystem](EntityID, const PositionComponent &pos, const ShapeComponent &shape)
    {
        // Positions are centre-bottom; submitRect takes the top-left corner.
        renderSystem.submitRect(shape.layer, shape.z, pos.x - shape.width * 0.5f, pos.y - shape.height,
                                shape.width, shape.height, shape.color);
    });
}

} // namespace flappy
