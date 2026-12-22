// Flappy's systems (flappy/ecs/Systems.h), each on a small hand-made world.
#include <doctest/doctest.h>

#include <vector>

#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/VelocityComponent.h"
#include "engine/events/EventBus.h"
#include "engine/utility/Random.h"
#include "flappy/content/FlappyTuning.h"
#include "flappy/ecs/Components.h"
#include "flappy/ecs/Systems.h"

namespace flappy
{
using engine::AABB;
using engine::CollisionComponent;
using engine::EntityID;
using engine::EventBus;
using engine::PositionComponent;
using engine::Random;
using engine::Registry;
using engine::Subscription;
using engine::VelocityComponent;

namespace
{
    const Playfield field{480.f, 720.f};

    EntityID makeBird(Registry &registry, float x, float bottomY, float size = 34.f)
    {
        const EntityID bird = registry.create();
        registry.add<PositionComponent>(bird, x, bottomY);
        registry.add<VelocityComponent>(bird, 0.f, 0.f);
        registry.add<CollisionComponent>(bird, 0.f, 0.f, size, size);
        registry.add<BirdComponent>(bird);
        return bird;
    }

    template <class E>
    struct Recorder
    {
        explicit Recorder(EventBus &bus) : sub(bus.subscribe<E>([this](const E &e) { seen.push_back(e); })) {}
        std::vector<E> seen;
        Subscription sub; // last: unsubscribes before seen goes
    };

    std::vector<EntityID> pipes(Registry &registry) { return registry.collect<PipeComponent>(); }
}

TEST_SUITE("Flappy systems")
{
    TEST_CASE("Flap sets the upward speed and publishes Flapped but no press or a dead bird does nothing")
    {
        Registry registry;
        EventBus bus;
        Recorder<Flapped> flaps(bus);
        const EntityID bird = makeBird(registry, 100.f, 300.f);

        CHECK_FALSE(FlapSystem::update(registry, bird, false, 500.f, bus));
        CHECK(FlapSystem::update(registry, bird, true, 500.f, bus));
        CHECK(registry.get<VelocityComponent>(bird)->vy == doctest::Approx(-500.f));

        registry.get<BirdComponent>(bird)->alive = false;
        CHECK_FALSE(FlapSystem::update(registry, bird, true, 500.f, bus));

        bus.dispatch();
        CHECK(flaps.seen.size() == 1);
    }

    TEST_CASE("Gravity accelerates and moves live birds, clamped to the max fall speed, and a dead one stays")
    {
        Registry registry;
        const EntityID bird = makeBird(registry, 100.f, 300.f);

        GravitySystem::update(registry, 1000.f, 900.f, 0.1f);
        CHECK(registry.get<VelocityComponent>(bird)->vy == doctest::Approx(100.f));
        CHECK(registry.get<PositionComponent>(bird)->y == doctest::Approx(305.f)); // by the average, 50 px/s
        GravitySystem::update(registry, 1000.f, 900.f, 5.f);
        CHECK(registry.get<VelocityComponent>(bird)->vy == doctest::Approx(900.f));
        CHECK(registry.get<PositionComponent>(bird)->y == doctest::Approx(2805.f));

        registry.get<VelocityComponent>(bird)->vy = 0.f;
        registry.get<BirdComponent>(bird)->alive = false;
        GravitySystem::update(registry, 1000.f, 900.f, 0.1f);
        CHECK(registry.get<VelocityComponent>(bird)->vy == doctest::Approx(0.f));
        CHECK(registry.get<PositionComponent>(bird)->y == doctest::Approx(2805.f));
    }

    TEST_CASE("spawnPair makes a top and a bottom pipe around the gap, right of the screen")
    {
        Registry registry;
        FlappyTuning t;
        PipeSpawnSystem::spawnPair(registry, t, field, 200.f, 300.f);

        const auto ids = pipes(registry);
        REQUIRE(ids.size() == 2);
        const float groundY = field.height - t.groundHeight;
        for (EntityID id : ids)
        {
            const auto &pos = *registry.get<PositionComponent>(id);
            const auto &col = *registry.get<CollisionComponent>(id);
            CHECK(pos.x == doctest::Approx(field.width + t.pipeWidth / 2.f));
            CHECK(registry.has<ShapeComponent>(id));
            const AABB box = col.resolve(pos.x, pos.y);
            if (registry.get<PipeComponent>(id)->top)
            {
                CHECK(box.y == doctest::Approx(0.f));
                CHECK(box.y + box.height == doctest::Approx(200.f)); // gap top
            }
            else
            {
                CHECK(box.y == doctest::Approx(400.f)); // gap bottom
                CHECK(box.y + box.height == doctest::Approx(groundY));
            }
        }
    }

    TEST_CASE("PipeSpawn spawns one pair per pipeSpacing scrolled, with the gap inside the margins")
    {
        Registry registry;
        Random random(42);
        FlappyTuning t;
        t.pipeSpacing = 100.f;
        const EntityID spawner = registry.create();
        registry.add<SpawnerComponent>(spawner);

        CHECK(PipeSpawnSystem::update(registry, random, t, field, 200.f, 50.f, 1.f) == 0); // 50 px
        CHECK(PipeSpawnSystem::update(registry, random, t, field, 200.f, 50.f, 1.f) == 1); // 100 px
        CHECK(PipeSpawnSystem::update(registry, random, t, field, 200.f, 250.f, 1.f) == 2); // 250 px
        CHECK(registry.get<SpawnerComponent>(spawner)->distance == doctest::Approx(50.f));
        CHECK(pipes(registry).size() == 6);

        for (int i = 0; i < 50; ++i)
            PipeSpawnSystem::update(registry, random, t, field, 200.f, 100.f, 1.f);
        const float groundY = field.height - t.groundHeight;
        for (EntityID id : pipes(registry))
        {
            const auto &pipe = *registry.get<PipeComponent>(id);
            const AABB box = registry.get<CollisionComponent>(id)->resolve(registry.get<PositionComponent>(id)->x,
                                                                           registry.get<PositionComponent>(id)->y);
            if (pipe.top)
                CHECK(box.height >= t.gapMargin - 0.01f);
            else
                CHECK(groundY - box.y >= t.gapMargin - 0.01f);
        }
    }

    TEST_CASE("Scroll sets every pipe's speed, and stops them")
    {
        Registry registry;
        PipeSpawnSystem::spawnPair(registry, FlappyTuning{}, field, 200.f, 300.f);

        ScrollSystem::update(registry, 150.f, false);
        for (EntityID id : pipes(registry))
            CHECK(registry.get<VelocityComponent>(id)->vx == doctest::Approx(-150.f));
        ScrollSystem::update(registry, 150.f, true);
        for (EntityID id : pipes(registry))
            CHECK(registry.get<VelocityComponent>(id)->vx == doctest::Approx(0.f));
    }

    TEST_CASE("PipeCleanup destroys only pipes fully left of the screen")
    {
        Registry registry;
        FlappyTuning t;
        PipeSpawnSystem::spawnPair(registry, t, field, 200.f, 300.f);
        const auto ids = pipes(registry);
        registry.get<PositionComponent>(ids[0])->x = -t.pipeWidth / 2.f + 1.f; // 1 px still visible
        registry.get<PositionComponent>(ids[1])->x = -t.pipeWidth / 2.f - 1.f;

        CHECK(PipeCleanupSystem::update(registry) == 1);
        CHECK(registry.alive(ids[0]));
        CHECK_FALSE(registry.alive(ids[1]));
    }

    TEST_CASE("Score: a pair counts once, when the bird's centre is past its right edge")
    {
        Registry registry;
        EventBus bus;
        Recorder<PipePassed> passed(bus);
        FlappyTuning t;
        const EntityID bird = makeBird(registry, 100.f, 300.f);
        PipeSpawnSystem::spawnPair(registry, t, field, 200.f, 300.f);

        for (EntityID id : pipes(registry))
            registry.get<PositionComponent>(id)->x = 100.f - t.pipeWidth / 2.f; // right edge at the bird
        CHECK(ScoreSystem::update(registry, bird, bus) == 0);

        for (EntityID id : pipes(registry))
            registry.get<PositionComponent>(id)->x -= 1.f;
        CHECK(ScoreSystem::update(registry, bird, bus) == 1);
        CHECK(ScoreSystem::update(registry, bird, bus) == 0);

        bus.dispatch();
        CHECK(passed.seen.size() == 1);
    }

    TEST_CASE("Crash: ground, ceiling and pipes are hits but open air is not, and it fires once")
    {
        Registry registry;
        EventBus bus;
        Recorder<BirdCrashed> crashes(bus);
        const float groundY = 640.f;

        const EntityID bird = makeBird(registry, 100.f, 300.f);
        CHECK_FALSE(CrashSystem::detect(registry, bird, groundY).has_value());

        registry.get<PositionComponent>(bird)->y = groundY;
        CHECK(CrashSystem::detect(registry, bird, groundY) == CrashCause::Ground);

        registry.get<PositionComponent>(bird)->y = 30.f; // top edge at -4
        CHECK(CrashSystem::detect(registry, bird, groundY) == CrashCause::Ceiling);

        registry.get<PositionComponent>(bird)->y = 300.f;
        PipeSpawnSystem::spawnPair(registry, FlappyTuning{}, field, 100.f, 500.f); // top pipe down to y=450
        for (EntityID id : pipes(registry))
            registry.get<PositionComponent>(id)->x = 100.f;
        CHECK(CrashSystem::detect(registry, bird, groundY) == CrashCause::Pipe);

        registry.get<VelocityComponent>(bird)->vy = 300.f;
        CrashSystem::update(registry, bird, groundY, bus);
        CrashSystem::update(registry, bird, groundY, bus);
        CHECK_FALSE(registry.get<BirdComponent>(bird)->alive);
        CHECK(registry.get<VelocityComponent>(bird)->vy == doctest::Approx(0.f));
        bus.dispatch();
        REQUIRE(crashes.seen.size() == 1);
        CHECK(crashes.seen[0].cause == CrashCause::Pipe);
    }
}

} // namespace flappy
