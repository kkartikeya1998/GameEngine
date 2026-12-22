// Tests for CreatureAISystem (pokemon_rpg/ecs/npc/CreatureAISystem.h). Every random
// choice comes from the injected Random (S05). Most tests assert properties
// that hold for any sequence; "the same seed gives the same wander path"
// checks determinism. The AI writes the creature's intent only (docs/11_actor_state,
// M03a): where it moves, and its hop, are checked after the real MovementSystem,
// as AIMovement runs it (the hop over the session's navigation, H07).
#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <variant>
#include <vector>

#include "pokemon_rpg/ecs/npc/CreatureAISystem.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/DirectionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/VelocityComponent.h"
#include "engine/physics/SpatialIndex.h"
#include "engine/utility/Random.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/ecs/actor/ActorIntentComponent.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"
#include "pokemon_rpg/ecs/battle/ReserveComponent.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"
#include "pokemon_rpg/ecs/movement/FreeMovementComponent.h"
#include "pokemon_rpg/ecs/movement/LocomotionComponent.h"
#include "pokemon_rpg/ecs/movement/LocomotionRules.h"
#include "pokemon_rpg/ecs/movement/MovementStateComponent.h"
#include "pokemon_rpg/ecs/movement/MovementSystem.h"
#include "pokemon_rpg/ecs/npc/TileRestrictionComponent.h"
#include "pokemon_rpg/ecs/npc/WanderAIComponent.h"
#include "pokemon_rpg/session/SessionNavigation.h"
#include "pokemon_rpg/session/SessionSpatial.h"
#include "pokemon_rpg/world/Map.h"

namespace pokemon_rpg
{
using engine::CollisionComponent;
using engine::DirectionComponent;
using engine::EntityID;
using engine::PositionComponent;
using engine::Random;
using engine::AABB;
using engine::Registry;
using engine::SpatialIndex;
using engine::Vec2f;
using engine::VelocityComponent;
using engine::Volume;

namespace
{
    const GameConfig kConfig{};
    const float T = kConfig.tileSize;
    const VerticalMotion::Jump kJump = VerticalMotion::jumpOf(kConfig.jump, T);
    const VerticalMotion::Hover kHover = VerticalMotion::hoverOf(kConfig.flight, T);

    // Nothing blocks anywhere.
    struct OpenNavigation final : INavigationQuery
    {
        bool inBounds(const AABB &) const override { return true; }
        bool isPassable(const AABB &, Traversal) const override { return true; }
        bool isBlocked(const Volume &, EntityID) const override { return false; }
        Floor floorUnder(const Volume &, EntityID) const override { return {}; }
    };

    // What the "wander" spawn gives a creature: the AI, its intent and a speed of 60 px/s.
    EntityID spawnCreature(Registry &registry, float x, float y)
    {
        EntityID id = registry.create();
        registry.add<PositionComponent>(id, x, y);
        registry.add<VelocityComponent>(id);
        registry.add<DirectionComponent>(id);
        registry.add<MovementStateComponent>(id);
        registry.add<ActorIntentComponent>(id);
        registry.add<FreeMovementComponent>(id, 60.f, 1.f);
        registry.add<WanderAIComponent>(id);
        return id;
    }

    const ActorIntentComponent &intentOf(const Registry &registry, EntityID id)
    {
        return *registry.get<ActorIntentComponent>(id);
    }

    // AIMovement: MovementSystem by the intent, then the presses go (ConsumeInputPresses).
    void aiMovement(Registry &registry, EntityID id, const INavigationQuery &navigation, float dt)
    {
        MovementSystem::update(registry, id, navigation, kJump, kHover, dt);
        registry.get<ActorIntentComponent>(id)->clearPresses();
    }

    struct PathPoint
    {
        CreatureState state;
        float x, y, targetX, targetY;

        bool operator==(const PathPoint &) const = default;
    };

    // Runs one creature for `frames` steps of 0.1 s with its own Random,
    // moving it by its intent (AIMovement, nothing in the way), and records
    // its state, position and target each step.
    std::vector<PathPoint> wanderPath(std::uint32_t seed, int frames)
    {
        Random random{seed};
        Registry registry;
        const OpenNavigation navigation;
        EntityID id = spawnCreature(registry, 5 * T + T * 0.5f, 5 * T + T * 0.5f);

        std::vector<PathPoint> path;
        for (int frame = 0; frame < frames; ++frame)
        {
            CreatureAISystem::update(registry, kConfig, random, 0.1f);
            aiMovement(registry, id, navigation, 0.1f);
            const auto &pos = *registry.get<PositionComponent>(id);
            const auto &ai = *registry.get<WanderAIComponent>(id);
            path.push_back({ai.state, pos.x, pos.y, ai.targetX, ai.targetY});
        }
        return path;
    }

    bool isTileCentre(float v) { return std::fmod(v - T * 0.5f, T) == 0.f; }

    // Expires the idle timer until the roll picks the hop (JUMP_CHANCE_DENOMINATOR),
    // undoing each walk it picks instead (nothing moves the creature here).
    // True if a hop was picked in 200 tries: the state is Jumping, or Idle
    // again with IDLE_TIMER_MIN when the hop couldn't start.
    bool rollHop(Registry &registry, EntityID id, Random &random)
    {
        auto &ai = *registry.get<WanderAIComponent>(id);
        for (int i = 0; i < 200; ++i)
        {
            ai.state = CreatureState::Idle;
            ai.stateTimer = 0.f;
            CreatureAISystem::update(registry, kConfig, random, 1.f / 60.f);
            if (ai.state != CreatureState::Moving)
                return true;
        }
        return false;
    }
}

// A 20 x 10 map of the config's tiles, all ground, and a wanderer with a
// 32 x 16 footprint and an elevation at a tile centre, right beside a low box
// (16 px tall, below jump.low). step() runs the fixed step's order:
// CreatureAI, then AIMovement (MovementSystem by the intent), then the
// presses are cleared.
struct HopWorld
{
    static constexpr float kStep = 1.f / 60.f;

    Map map{20, 10, T};
    Registry registry;
    SpatialIndex index;
    SessionNavigation navigation{map, registry, index};
    Random random{5};
    EntityID creature = spawn();

    EntityID spawn()
    {
        const EntityID id = spawnCreature(registry, 5 * T + T * 0.5f, 5 * T + T * 0.5f);
        registry.add<CollisionComponent>(id, 0.f, 0.f, 32.f, 16.f);
        registry.add<ElevationComponent>(id);
        // The low box: its left edge 1 px right of the creature's footprint.
        const EntityID box = registry.create();
        registry.add<PositionComponent>(box, 5 * T + T * 0.5f + 16.f + 1.f + 16.f, 5 * T + T * 0.5f);
        registry.add<CollisionComponent>(box, 0.f, 0.f, 32.f, 32.f).sizeZ = 16.f;
        SessionSpatial::rebuild(index, registry, map);
        return id;
    }

    void step()
    {
        CreatureAISystem::update(registry, kConfig, random, kStep);
        move();
    }

    // AIMovement alone.
    void move()
    {
        aiMovement(registry, creature, navigation, kStep);
        SessionSpatial::reindex(index, registry, creature, T);
    }

    WanderAIComponent &ai() { return *registry.get<WanderAIComponent>(creature); }
    const ElevationComponent &elevation() const { return *registry.get<ElevationComponent>(creature); }
    const PositionComponent &pos() const { return *registry.get<PositionComponent>(creature); }
};

TEST_SUITE("CreatureAISystem")
{
    TEST_CASE("Idle with time left stops the creature and counts down")
    {
        Random random{1}; // unused by this path
        Registry registry;
        EntityID id = spawnCreature(registry, 0.f, 0.f);
        registry.get<WanderAIComponent>(id)->stateTimer = 1.f;

        CreatureAISystem::update(registry, kConfig, random, 0.25f);

        auto &ai = *registry.get<WanderAIComponent>(id);
        CHECK(ai.state == CreatureState::Idle);
        CHECK(ai.stateTimer == doctest::Approx(0.75f));
        CHECK(intentOf(registry, id).move == Vec2f{0.f, 0.f});
        CHECK_FALSE(intentOf(registry, id).jump);
    }

    TEST_CASE("Idle expiry either jumps or picks a tile-centre target within the wander radius")
    {
        Random random{1234};
        bool sawJump = false;
        bool sawMove = false;

        for (int trial = 0; trial < 200; ++trial)
        {
            Registry registry;
            const float x = 5 * T + T * 0.5f;
            const float y = 5 * T + T * 0.5f;
            EntityID id = spawnCreature(registry, x, y);
            registry.add<ElevationComponent>(id);

            CreatureAISystem::update(registry, kConfig, random, 0.1f); // timer starts at 0

            auto &ai = *registry.get<WanderAIComponent>(id);
            if (ai.state == CreatureState::Jumping)
            {
                sawJump = true;
                CHECK(intentOf(registry, id).jump); // a request: still on the ground
                CHECK(intentOf(registry, id).move == Vec2f{0.f, 0.f});
                CHECK(registry.get<ElevationComponent>(id)->grounded());

                aiMovement(registry, id, OpenNavigation{}, 0.1f);
                CHECK(registry.get<ElevationComponent>(id)->airborne()); // took off
                CHECK(registry.get<ElevationComponent>(id)->jumpBuffer == 0.f);
                CHECK(registry.get<VelocityComponent>(id)->vx == 0.f);
            }
            else
            {
                REQUIRE(ai.state == CreatureState::Moving);
                sawMove = true;
                CHECK(isTileCentre(ai.targetX));
                CHECK(isTileCentre(ai.targetY));
                CHECK(std::abs(ai.targetX - x) <= CreatureAISystem::WANDER_RADIUS_TILES * T);
                CHECK(std::abs(ai.targetY - y) <= CreatureAISystem::WANDER_RADIUS_TILES * T);
            }
        }

        CHECK(sawJump);
        CHECK(sawMove);
    }

    TEST_CASE("a tile restriction with no reachable tile keeps the target on the creature")
    {
        Random random{99};
        for (int trial = 0; trial < 50; ++trial)
        {
            Registry registry;
            EntityID id = spawnCreature(registry, 10.f, 20.f);
            registry.add<TileRestrictionComponent>(id, std::unordered_set<TileCoord, TileCoordHash>{{50, 50}});

            CreatureAISystem::update(registry, kConfig, random, 0.1f);

            auto &ai = *registry.get<WanderAIComponent>(id);
            if (ai.state == CreatureState::Moving)
            {
                CHECK(ai.targetX == 10.f);
                CHECK(ai.targetY == 20.f);
            }
        }
    }

    TEST_CASE("Moving asks to move towards the target - AIMovement walks it there at its speed")
    {
        Random random{1}; // unused by this path
        Registry registry;
        EntityID id = spawnCreature(registry, 0.f, 0.f);
        auto &ai = *registry.get<WanderAIComponent>(id);
        ai.state = CreatureState::Moving;
        ai.targetX = 100.f;
        ai.targetY = 0.f;

        CreatureAISystem::update(registry, kConfig, random, 0.1f);

        CHECK(intentOf(registry, id).move.x == doctest::Approx(1.f));
        CHECK(intentOf(registry, id).move.y == doctest::Approx(0.f));
        CHECK(registry.get<VelocityComponent>(id)->vx == 0.f); // the AI writes no velocity (D95)
        CHECK(ai.state == CreatureState::Moving);
        CHECK(ai.movingElapsed == doctest::Approx(0.1f));

        aiMovement(registry, id, OpenNavigation{}, 0.1f);
        CHECK(registry.get<VelocityComponent>(id)->vx == doctest::Approx(60.f)); // its FreeMovementComponent's
        CHECK(registry.get<PositionComponent>(id)->x == doctest::Approx(6.f));
        CHECK(registry.get<MovementStateComponent>(id)->current == MovementState::Walking);
    }

    TEST_CASE("Moving within the arrive threshold stops and idles for 2 to 4 seconds")
    {
        Random random{7};
        Registry registry;
        EntityID id = spawnCreature(registry, 0.f, 0.f);
        auto &ai = *registry.get<WanderAIComponent>(id);
        ai.state = CreatureState::Moving;
        ai.targetX = 1.f;
        ai.targetY = 0.f;
        ai.movingElapsed = 1.f;

        CreatureAISystem::update(registry, kConfig, random, 0.1f);

        CHECK(ai.state == CreatureState::Idle);
        CHECK(ai.stateTimer >= CreatureAISystem::IDLE_TIMER_MIN);
        CHECK(ai.stateTimer < CreatureAISystem::IDLE_TIMER_MIN + CreatureAISystem::IDLE_TIMER_MAX_ADD);
        CHECK(ai.movingElapsed == 0.f);
        CHECK(intentOf(registry, id).move == Vec2f{0.f, 0.f});
    }

    TEST_CASE("Moving for longer than the timeout gives up and idles briefly")
    {
        Random random{1}; // unused by this path
        Registry registry;
        EntityID id = spawnCreature(registry, 0.f, 0.f);
        auto &ai = *registry.get<WanderAIComponent>(id);
        ai.state = CreatureState::Moving;
        ai.targetX = 1000.f;
        ai.movingElapsed = CreatureAISystem::MOVING_TIMEOUT - 0.05f;

        CreatureAISystem::update(registry, kConfig, random, 0.1f);

        CHECK(ai.state == CreatureState::Idle);
        CHECK(ai.stateTimer == doctest::Approx(CreatureAISystem::IDLE_AFTER_TIMEOUT));
        CHECK(intentOf(registry, id).move == Vec2f{0.f, 0.f});
    }

    TEST_CASE("a hop rises, lands where it took off, then idles for the minimum idle time")
    {
        HopWorld w;
        const float x0 = w.pos().x;
        const float y0 = w.pos().y;
        REQUIRE(rollHop(w.registry, w.creature, w.random));
        REQUIRE(w.ai().state == CreatureState::Jumping);
        CHECK(intentOf(w.registry, w.creature).jump);
        CHECK(w.elevation().grounded());

        // The take-off step's AIMovement: the press takes off, up from the ground.
        w.move();
        CHECK(w.elevation().airborne());
        CHECK(w.elevation().jumpBuffer == 0.f);
        CHECK(w.elevation().z > 0.f);

        float apex = 0.f;
        int steps = 0;
        while (w.ai().state == CreatureState::Jumping && steps < 120)
        {
            w.step();
            ++steps;
            apex = std::max(apex, w.elevation().z);
            CHECK(w.elevation().jumpBuffer == 0.f);
            CHECK(w.registry.get<VelocityComponent>(w.creature)->vx == 0.f);
            CHECK(w.registry.get<VelocityComponent>(w.creature)->vy == 0.f);
            CHECK(w.registry.get<MovementStateComponent>(w.creature)->current == MovementState::Idle);
        }
        // jump.airTime 0.55 s at 60 steps a second (the first was the take-off step's).
        CHECK(steps >= 32);
        CHECK(steps <= 35);
        CHECK(apex == doctest::Approx(kConfig.jump.height * T).epsilon(0.01));
        CHECK(w.ai().state == CreatureState::Idle);
        CHECK(w.ai().stateTimer == doctest::Approx(CreatureAISystem::IDLE_TIMER_MIN));
        CHECK(w.elevation().grounded());
        CHECK(w.elevation().z == 0.f);
        CHECK(w.pos().x == x0); // in place: the low box beside it isn't crossed
        CHECK(w.pos().y == y0);
    }

    TEST_CASE("the hop doesn't end in its take-off step: CreatureAI runs before AIMovement")
    {
        HopWorld w;
        REQUIRE(rollHop(w.registry, w.creature, w.random));
        REQUIRE(w.ai().state == CreatureState::Jumping);
        w.move();
        w.step(); // the next step's CreatureAI sees it airborne
        CHECK(w.ai().state == CreatureState::Jumping);
        CHECK(w.elevation().airborne());
    }

    TEST_CASE("a hop rolled in the landing recovery doesn't start and leaves no press behind")
    {
        HopWorld w;
        auto &elevation = *w.registry.get<ElevationComponent>(w.creature);
        elevation.recovery = 0.1f;
        REQUIRE(rollHop(w.registry, w.creature, w.random));
        CHECK(w.ai().state == CreatureState::Idle);
        CHECK(w.ai().stateTimer == doctest::Approx(CreatureAISystem::IDLE_TIMER_MIN));
        CHECK(elevation.grounded());
        CHECK_FALSE(intentOf(w.registry, w.creature).jump); // no press at all
        CHECK(elevation.jumpBuffer == 0.f);

        // The recovery runs out and still nothing takes off: no press was kept.
        for (int i = 0; i < 30; ++i)
            w.move();
        CHECK(elevation.grounded());
        CHECK(elevation.z == 0.f);
    }

    TEST_CASE("a flyer never hops: the roll idles again and presses nothing (D113)")
    {
        HopWorld w;
        w.registry.add<LocomotionComponent>(w.creature, Flying{}, LocomotionKinds{LocomotionKind::Flying});
        REQUIRE(rollHop(w.registry, w.creature, w.random));
        CHECK(w.ai().state == CreatureState::Idle);
        CHECK(w.ai().stateTimer == doctest::Approx(CreatureAISystem::IDLE_TIMER_MIN));
        CHECK_FALSE(intentOf(w.registry, w.creature).jump);
    }

    TEST_CASE("a creature that may walk and fly lands and takes off by the roll (D110)")
    {
        HopWorld w;
        w.registry.add<LocomotionComponent>(w.creature, Flying{}, LocomotionKinds{LocomotionKind::Flying});
        w.registry.get<LocomotionComponent>(w.creature)->modes.add(LocomotionKind::OnFoot);
        for (int i = 0; i < 120; ++i)
            w.move(); // up first
        REQUIRE(w.elevation().hovering());

        // Rolls idle ends until it asks for the other mode, undoing each walk it picks instead.
        auto rollModeChange = [&w]() -> std::optional<LocomotionKind>
        {
            for (int i = 0; i < 200; ++i)
            {
                w.ai().state = CreatureState::Idle;
                w.ai().stateTimer = 0.f;
                CreatureAISystem::update(w.registry, kConfig, w.random, HopWorld::kStep);
                auto &intent = *w.registry.get<ActorIntentComponent>(w.creature);
                if (const auto asked = intent.locomotion)
                    return asked;
                intent.clearPresses();
                intent.move = {0.f, 0.f};
            }
            return std::nullopt;
        };

        const auto land = rollModeChange();
        REQUIRE(land.has_value());
        CHECK(*land == LocomotionKind::OnFoot);
        CHECK(w.ai().state == CreatureState::Idle);
        CHECK(w.ai().stateTimer == doctest::Approx(CreatureAISystem::IDLE_TIMER_MIN));
        w.move(); // AIMovement takes it: landing
        CHECK(LocomotionRules::isLanding(w.registry.get<LocomotionComponent>(w.creature)));
        for (int i = 0; i < 120; ++i)
            w.move();
        CHECK(std::holds_alternative<OnFoot>(w.registry.get<LocomotionComponent>(w.creature)->mode));
        CHECK(w.elevation().grounded());

        const auto takeOff = rollModeChange();
        REQUIRE(takeOff.has_value());
        CHECK(*takeOff == LocomotionKind::Flying);
        w.move();
        CHECK(std::holds_alternative<Flying>(w.registry.get<LocomotionComponent>(w.creature)->mode));
        CHECK(w.elevation().hovering());
    }

    TEST_CASE("a creature with one mode never asks to change it")
    {
        HopWorld w;
        w.registry.add<LocomotionComponent>(w.creature, Flying{}, LocomotionKinds{LocomotionKind::Flying});
        for (int i = 0; i < 200; ++i)
        {
            w.ai().state = CreatureState::Idle;
            w.ai().stateTimer = 0.f;
            CreatureAISystem::update(w.registry, kConfig, w.random, HopWorld::kStep);
            CHECK_FALSE(intentOf(w.registry, w.creature).locomotion.has_value());
        }
    }

    TEST_CASE("without an elevation the hop ends at once and it idles for the minimum idle time")
    {
        Random random{1};
        Registry registry;
        EntityID id = spawnCreature(registry, 5 * T, 5 * T);
        REQUIRE(rollHop(registry, id, random));
        auto &ai = *registry.get<WanderAIComponent>(id);
        CHECK(ai.state == CreatureState::Idle);
        CHECK(ai.stateTimer == doctest::Approx(CreatureAISystem::IDLE_TIMER_MIN));

        ai.state = CreatureState::Jumping; // e.g. its elevation went away
        CreatureAISystem::update(registry, kConfig, random, 0.1f);
        CHECK(ai.state == CreatureState::Idle);
        CHECK(ai.stateTimer == doctest::Approx(CreatureAISystem::IDLE_TIMER_MIN));
        CHECK(intentOf(registry, id).move == Vec2f{0.f, 0.f});
        CHECK_FALSE(intentOf(registry, id).jump);
    }

    TEST_CASE("a creature mid-hop when its battle starts still lands, and idles when the battle ends")
    {
        HopWorld w;
        REQUIRE(rollHop(w.registry, w.creature, w.random));
        REQUIRE(w.ai().state == CreatureState::Jumping);
        w.move(); // the take-off
        w.registry.add<CombatantComponent>(w.creature).side = BattleSide::Opponent;
        for (int i = 0; i < 60; ++i)
            w.step(); // CreatureAI skips it; AIMovement still steps z
        CHECK(w.elevation().grounded());
        CHECK(w.elevation().z == 0.f);
        CHECK(w.ai().state == CreatureState::Jumping); // kept as it was

        w.registry.remove<CombatantComponent>(w.creature);
        w.step();
        CHECK(w.ai().state == CreatureState::Idle);
        CHECK(w.ai().stateTimer == doctest::Approx(CreatureAISystem::IDLE_TIMER_MIN));
    }

    TEST_CASE("an entity missing a required component is skipped")
    {
        Random random{1}; // unused by this path
        Registry registry;
        EntityID id = registry.create();
        registry.add<WanderAIComponent>(id);
        registry.add<PositionComponent>(id, 0.f, 0.f);

        CreatureAISystem::update(registry, kConfig, random, 1.f);

        CHECK(registry.get<WanderAIComponent>(id)->state == CreatureState::Idle);
        CHECK(registry.get<WanderAIComponent>(id)->stateTimer == 0.f);
    }

    TEST_CASE("a combatant does not wander: its intent and wander state are left as they are")
    {
        Random random{1};
        Registry registry;
        EntityID id = spawnCreature(registry, 5 * T, 5 * T);
        registry.get<ActorIntentComponent>(id)->move = {0.5f, 0.f}; // the battle AI's
        auto &ai = *registry.get<WanderAIComponent>(id);
        ai.state = CreatureState::Idle;
        ai.stateTimer = 0.1f; // would expire in this update
        registry.add<CombatantComponent>(id).side = BattleSide::Opponent;

        CreatureAISystem::update(registry, kConfig, random, 1.f);

        CHECK(registry.get<WanderAIComponent>(id)->state == CreatureState::Idle);
        CHECK(registry.get<WanderAIComponent>(id)->stateTimer == doctest::Approx(0.1f));
        CHECK(intentOf(registry, id).move == Vec2f{0.5f, 0.f}); // untouched

        registry.remove<CombatantComponent>(id); // the battle ended
        CreatureAISystem::update(registry, kConfig, random, 1.f);
        CHECK(registry.get<WanderAIComponent>(id)->state != CreatureState::Idle); // wanders again
    }

    TEST_CASE("a reserve of a battle does not wander either (D137)")
    {
        Random random{1};
        Registry registry;
        const EntityID id = spawnCreature(registry, 5 * T, 5 * T);
        registry.get<ActorIntentComponent>(id)->move = {0.5f, 0.f}; // the battle AI's
        registry.get<WanderAIComponent>(id)->state = CreatureState::Idle;
        registry.get<WanderAIComponent>(id)->stateTimer = 0.1f; // would expire in this update
        registry.add<ReserveComponent>(id);

        CreatureAISystem::update(registry, kConfig, random, 1.f);
        CHECK(registry.get<WanderAIComponent>(id)->state == CreatureState::Idle);
        CHECK(registry.get<WanderAIComponent>(id)->stateTimer == doctest::Approx(0.1f));
        CHECK(intentOf(registry, id).move == Vec2f{0.5f, 0.f}); // untouched

        registry.remove<ReserveComponent>(id);
        CreatureAISystem::update(registry, kConfig, random, 1.f);
        CHECK(registry.get<WanderAIComponent>(id)->state != CreatureState::Idle);
    }

    TEST_CASE("the same seed gives the same wander path")
    {
        const std::vector<PathPoint> first = wanderPath(42, 600); // 60 s: many Idle/Moving/Jumping cycles
        const std::vector<PathPoint> second = wanderPath(42, 600);
        CHECK(first == second);

        // The path really wanders: it leaves the spawn point and changes target.
        bool moved = false;
        bool retargeted = false;
        for (const PathPoint &p : first)
        {
            moved = moved || p.x != first.front().x || p.y != first.front().y;
            retargeted = retargeted || p.targetX != first.front().targetX || p.targetY != first.front().targetY;
        }
        CHECK(moved);
        CHECK(retargeted);

        // And the seed matters (true for these two seeds; any two could collide).
        CHECK(wanderPath(7, 600) != first);
    }

    TEST_CASE("wander targets use the injected tile size")
    {
        GameConfig config;
        config.tileSize = 32.f;
        Random random{3};
        for (int trial = 0; trial < 50; ++trial)
        {
            Registry registry;
            EntityID id = spawnCreature(registry, 10 * 32.f + 16.f, 10 * 32.f + 16.f);
            CreatureAISystem::update(registry, config, random, 0.1f);

            const auto &ai = *registry.get<WanderAIComponent>(id);
            if (ai.state != CreatureState::Moving)
                continue;
            CHECK(std::fmod(ai.targetX - 16.f, 32.f) == 0.f);
            CHECK(std::fmod(ai.targetY - 16.f, 32.f) == 0.f);
            CHECK(std::abs(ai.targetX - (10 * 32.f + 16.f)) <= CreatureAISystem::WANDER_RADIUS_TILES * 32.f);
            CHECK(std::abs(ai.targetY - (10 * 32.f + 16.f)) <= CreatureAISystem::WANDER_RADIUS_TILES * 32.f);
        }
    }
}

} // namespace pokemon_rpg
