// Tests for the session schedule (pokemon_rpg/session/SessionSchedule.h), without a
// GameSession: the order table, and the schedule running against a bare
// registry. Guards against accidental reordering (ARCHITECTURE §5.3).
#include <doctest/doctest.h>

#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "TestAssets.h"
#include "TestPresenter.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CameraComponent.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/DirectionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/VelocityComponent.h"
#include "engine/ecs/systems/AnimationSystem.h"
#include "engine/time/FrameTime.h"
#include "engine/utility/Random.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/domain/battle/BattleDirector.h"
#include "pokemon_rpg/domain/interaction/InteractionDirector.h"
#include "pokemon_rpg/domain/interaction/InteractionFlags.h"
#include "pokemon_rpg/domain/health/HealthService.h"
#include "pokemon_rpg/domain/inventory/InventoryService.h"
#include "pokemon_rpg/domain/progression/EvolutionService.h"
#include "pokemon_rpg/domain/progression/ProgressionService.h"
#include "pokemon_rpg/content/metadata/Species.h"
#include "pokemon_rpg/ecs/battle/Experience.h"
#include "pokemon_rpg/events/WorldEvents.h"
#include "pokemon_rpg/ecs/battle/ExperienceComponent.h"
#include "pokemon_rpg/content/metadata/MoveMetadata.h"
#include "pokemon_rpg/ecs/actor/ActionComponent.h"
#include "pokemon_rpg/ecs/actor/ActorAction.h"
#include "pokemon_rpg/ecs/actor/ActorIntentComponent.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"
#include "pokemon_rpg/ecs/battle/CreatureComponent.h"
#include "pokemon_rpg/ecs/battle/DashState.h"
#include "pokemon_rpg/ecs/battle/MovesetComponent.h"
#include "pokemon_rpg/ecs/health/HealthComponent.h"
#include "pokemon_rpg/ecs/battle/MoveHit.h"
#include "pokemon_rpg/ecs/movement/FreeMovementComponent.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"
#include "pokemon_rpg/ecs/movement/MovementStateComponent.h"
#include "pokemon_rpg/ecs/npc/WanderAIComponent.h"
#include "pokemon_rpg/ecs/player/PlayerControlComponent.h"
#include "pokemon_rpg/session/SessionNavigation.h"
#include "pokemon_rpg/session/SessionSchedule.h"
#include "pokemon_rpg/world/Map.h"
#include "pokemon_rpg/world/SpatialIndex.h"

namespace pokemon_rpg
{
using engine::AABB;
using engine::AnimationSystem;
using engine::AssetDatabase;
using engine::AssetHandle;
using engine::CameraComponent;
using engine::CollisionComponent;
using engine::DirectionComponent;
using engine::EntityID;
using engine::EventBus;
using engine::FrameTime;
using engine::PositionComponent;
using engine::Random;
using engine::Registry;
using engine::Stage;
using engine::Vec2f;
using engine::VelocityComponent;

namespace
{
    using Names = std::vector<std::string_view>;

    struct Fixture
    {
        std::unique_ptr<AssetDatabase> assets = TestAssets::makeAssets({"scripts", "creatures", "evolution"}); // items, moves, seed -> sprout
        Registry registry;
        GameConfig config;
        Map map{4, 4, config.tileSize};
        PlayerControlComponent intent;
        EntityID player{};
        EntityID camera{};
        EventBus events;
        Random random{1};
        AnimationSystem animation{*assets};
        ItemGrantFn grant = [](EntityID, const std::string &, int) { return true; };
        std::vector<std::pair<std::string, std::string>> mapChanges;
        MapChangeFn changeMap = [this](const std::string &scene, const std::string &spawn)
        { mapChanges.emplace_back(scene, spawn); };
        HealthService health{registry};
        InventoryService inventory{registry, health, *assets, events, config.tileSize};
        TestPresenter presenter;
        InteractionFlags flags;
        BattleDirector battles{registry, health, *assets, events, random, config};
        InteractionDirector interactions{registry, *assets, events, inventory, battles, presenter, flags};
        EvolutionService evolution{registry, health, *assets, events, [](EntityID, const std::string &) {}};
        ProgressionService progression{registry, health, evolution, presenter, *assets, events, config};
        std::vector<MoveHit> hits;
        SpatialIndex spatial;
        SessionNavigation navigation{map, registry, spatial};
        SessionContext ctx{registry, map,    navigation, spatial,   intent,    player, camera,      events,
                           config,   random, animation,  grant,     changeMap, hits,        battles, interactions,
                           progression};
        SessionScheduler scheduler;

        Fixture() { buildSessionSchedule(scheduler); }

        // A creature with a 16 x 16 box at (x, y), its bottom centre.
        EntityID creature(float x, float y)
        {
            const EntityID id = registry.create();
            registry.add<PositionComponent>(id, x, y);
            registry.add<CollisionComponent>(id, -8.f, -16.f, 16.f, 16.f);
            registry.add<CreatureComponent>(id);
            registry.add<ActionComponent>(id); // the creature spawn's (D94)
            registry.add<HealthComponent>(id, 19, 19);
            return id;
        }

        // The player (Tackle in slot 0) and a creature 2 tiles to its right;
        // with `battle`, the two fight.
        EntityID readyToFight(bool battle = true)
        {
            const float T = config.tileSize;
            player = creature(T * 0.5f, T * 2.f);
            MovesetComponent &moves = registry.add<MovesetComponent>(player);
            moves.slots[0] = assets->handle<MoveMetadata>("tackle");
            moves.count = 1;
            const EntityID wild = creature(T * 2.5f, T * 2.f);
            if (battle)
                REQUIRE(battles.start({player, wild}, {}).ok());
            return wild;
        }

        // Presses the attack key of `slot`, aimed at `aim`.
        void pressAttack(std::size_t slot, Vec2f aim)
        {
            intent.attackRequested = true;
            intent.attackSlot = slot;
            intent.aim = aim;
        }

        bool dashing() const { return ActorAction::motion<DashState>(registry.get<ActionComponent>(player)) != nullptr; }
        float cooldown() const { return registry.get<CombatantComponent>(player)->cooldown; }
    };

    FrameTime frame(int fixedSteps)
    {
        FrameTime ft;
        ft.dt = 1.0 / 60.0;
        ft.fixedDt = 1.0 / 60.0;
        ft.fixedSteps = fixedSteps;
        return ft;
    }
}

TEST_SUITE("SessionSchedule")
{
    TEST_CASE("systems are registered in the ARCHITECTURE 5.3 order")
    {
        Fixture f;
        CHECK(f.scheduler.order(Stage::Input).empty());
        CHECK(f.scheduler.order(Stage::FixedUpdate) ==
              Names{"SpatialIndex", "PlayerIntent", "PlayerMovement", "CreatureAI", "BattleAI", "AIMovement", "BattleCommands", "MoveMotion", "BattleResolve", "Direction", "VelocityIntegration", "ItemPickup",
                    "Warp", "InteractionDetect", "TouchDetect", "ProximityDetect", "Lifetime", "ConsumeInputPresses"});
        CHECK(f.scheduler.order(Stage::Update) == Names{"InteractionDirector"});
        CHECK(f.scheduler.order(Stage::PostUpdate) ==
              Names{"EvolutionCheck", "MovementAnimation", "HealthBar", "FloatingText"});
        CHECK(f.scheduler.order(Stage::Presentation) == Names{"Animation", "Camera"});
        CHECK(f.scheduler.size() == 25);
    }

    TEST_CASE("every system tolerates a registry with no player or camera")
    {
        Fixture f;
        f.intent.move = {1.f, 0.f};
        f.intent.interactRequested = true;
        CHECK_NOTHROW(f.scheduler.runFrame(f.ctx, frame(3)));
        CHECK(f.events.pendingCount() == 0);
    }

    TEST_CASE("presses are cleared after a fixed step and kept when the frame has none")
    {
        Fixture f;
        f.intent.interactRequested = true;
        f.intent.jumpRequested = true;
        f.intent.attackRequested = true;
        f.intent.move = {0.f, 1.f};

        f.scheduler.runFrame(f.ctx, frame(0));
        CHECK(f.intent.interactRequested);
        CHECK(f.intent.jumpRequested);
        CHECK(f.intent.attackRequested);

        f.scheduler.runFrame(f.ctx, frame(2));
        CHECK_FALSE(f.intent.interactRequested);
        CHECK_FALSE(f.intent.jumpRequested);
        CHECK_FALSE(f.intent.attackRequested);
        CHECK(f.intent.move.y == 1.f); // held input is the caller's to overwrite
    }

    TEST_CASE("an attack press uses its slot's move in the next fixed step, and only once")
    {
        Fixture f;
        const float T = f.config.tileSize;
        f.readyToFight();
        f.pressAttack(0, {T * 2.5f - 8.f, T * 2.f - 24.f}); // the other's box centre (resolve: x - 8 - 8, y - 16 - 16, 16 x 16)

        f.scheduler.runFrame(f.ctx, frame(0)); // no fixed step: kept
        CHECK_FALSE(f.dashing());
        CHECK(f.intent.attackRequested);

        f.scheduler.runFrame(f.ctx, frame(1));
        CHECK(f.dashing());
        CHECK(f.cooldown() == doctest::Approx(0.8f)); // Tackle's: set in this step
        CHECK_FALSE(f.intent.attackRequested);
        CHECK_FALSE(f.registry.get<CombatantComponent>(f.player)->intent.attack);

        // The dash returns and the cooldown runs out; with no new press, no new dash.
        for (int i = 0; i < 120 && (f.dashing() || f.cooldown() > 0.f); ++i)
            f.scheduler.runFrame(f.ctx, frame(1));
        REQUIRE_FALSE(f.dashing());
        REQUIRE(f.cooldown() == 0.f);
        f.scheduler.runFrame(f.ctx, frame(1));
        CHECK_FALSE(f.dashing());
    }

    TEST_CASE("the camera stays on the dash's origin while the player dashes")
    {
        Fixture f;
        const float T = f.config.tileSize;
        f.readyToFight();
        f.camera = f.registry.create();
        CameraComponent &cam = f.registry.add<CameraComponent>(f.camera);
        cam.viewWidth = T; // smaller than the 4 x 4 tile map, so it follows on both axes
        cam.viewHeight = T;
        f.scheduler.runFrame(f.ctx, frame(1));
        const float startX = f.registry.get<CameraComponent>(f.camera)->centerX;
        const float startY = f.registry.get<CameraComponent>(f.camera)->centerY;

        f.pressAttack(0, {T * 2.5f - 8.f, T * 2.f - 24.f});
        f.scheduler.runFrame(f.ctx, frame(1));
        f.scheduler.runFrame(f.ctx, frame(1));
        REQUIRE(f.dashing());
        REQUIRE(f.registry.get<PositionComponent>(f.player)->x > T * 0.5f); // it moved right
        CHECK(f.registry.get<CameraComponent>(f.camera)->centerX == startX);
        CHECK(f.registry.get<CameraComponent>(f.camera)->centerY == startY);
    }

    TEST_CASE("an attack press with no battle, or on an empty slot, does nothing and is dropped")
    {
        Fixture f;
        const float T = f.config.tileSize;
        const EntityID wild = f.readyToFight(false);
        f.pressAttack(0, {T * 2.5f, T * 2.f});
        CHECK_NOTHROW(f.scheduler.runFrame(f.ctx, frame(1)));
        CHECK_FALSE(f.dashing());
        CHECK_FALSE(f.intent.attackRequested);
        CHECK_FALSE(f.registry.has<CombatantComponent>(f.player));

        REQUIRE(f.battles.start({f.player, wild}, {}).ok());
        for (std::size_t slot : {std::size_t{1}, std::size_t{3}})
        {
            f.pressAttack(slot, {T * 2.5f, T * 2.f});
            f.scheduler.runFrame(f.ctx, frame(1));
            CHECK_FALSE(f.dashing());
            CHECK(f.cooldown() == 0.f);
            CHECK_FALSE(f.intent.attackRequested);
            CHECK_FALSE(f.registry.get<CombatantComponent>(f.player)->intent.attack);
        }
    }

    TEST_CASE("an attack press refused on cooldown is dropped, not used when the cooldown runs out")
    {
        Fixture f;
        const float T = f.config.tileSize;
        f.readyToFight();
        f.registry.get<CombatantComponent>(f.player)->cooldown = 1.5f / 60.f; // half a step after this one
        f.pressAttack(0, {T * 2.5f, T * 2.f});

        f.scheduler.runFrame(f.ctx, frame(1));
        CHECK_FALSE(f.dashing());
        CHECK(f.cooldown() > 0.f);
        f.scheduler.runFrame(f.ctx, frame(1));
        CHECK(f.cooldown() == 0.f);
        CHECK_FALSE(f.dashing());
    }

    TEST_CASE("PlayerIntent copies the session's move, sprint and jump press to the player; every press lasts one step")
    {
        Fixture f;
        const float T = f.config.tileSize;
        f.player = f.registry.create();
        f.registry.add<PositionComponent>(f.player, T * 2.5f, T * 2.5f);
        f.registry.add<VelocityComponent>(f.player);
        f.registry.add<DirectionComponent>(f.player);
        f.registry.add<MovementStateComponent>(f.player);
        f.registry.add<FreeMovementComponent>(f.player, 60.f, 2.f);
        f.registry.add<ElevationComponent>(f.player);
        f.registry.add<ActorIntentComponent>(f.player);
        const EntityID other = f.registry.create(); // an AI's, pressed by its brain
        f.registry.add<ActorIntentComponent>(other).jump = true; // same pool: looked up again below
        f.intent.move = {0.f, -1.f};
        f.intent.sprinting = true;
        f.intent.jumpRequested = true;

        f.scheduler.runFrame(f.ctx, frame(1));

        const auto &intent = *f.registry.get<ActorIntentComponent>(f.player);
        CHECK(intent.move == Vec2f{0.f, -1.f}); // held: kept until the input changes
        CHECK(intent.sprint);
        CHECK(f.registry.get<VelocityComponent>(f.player)->vy == doctest::Approx(-120.f)); // moved by it, sprinting
        CHECK(f.registry.get<MovementStateComponent>(f.player)->current == MovementState::Sprinting);
        CHECK(f.registry.get<ElevationComponent>(f.player)->airborne()); // the press reached MovementSystem
        CHECK_FALSE(intent.jump); // and was cleared at the end of the step
        CHECK_FALSE(f.registry.get<ActorIntentComponent>(other)->jump);
        CHECK_FALSE(f.intent.jumpRequested);
    }

    TEST_CASE("after a fixed step the index holds the moved player at its new box")
    {
        Fixture f;
        const float T = f.config.tileSize;
        f.player = f.registry.create();
        f.registry.add<PositionComponent>(f.player, T * 0.5f, T);
        f.registry.add<VelocityComponent>(f.player);
        f.registry.add<DirectionComponent>(f.player);
        f.registry.add<MovementStateComponent>(f.player);
        f.registry.add<FreeMovementComponent>(f.player, 1.5f * T * 60.f); // 1.5 tiles per step
        f.registry.add<ActorIntentComponent>(f.player);
        f.registry.add<CollisionComponent>(f.player, 0.f, 0.f, 32.f, 32.f);
        f.intent.move = {1.f, 0.f};

        f.scheduler.runFrame(f.ctx, frame(1));

        const auto *pos = f.registry.get<PositionComponent>(f.player);
        REQUIRE(pos->x > T * 1.5f); // left its starting cell
        auto findsPlayer = [&](const AABB &box)
        { return f.spatial.query(box, [&](EntityID id) { return id == f.player; }); };
        CHECK_FALSE(findsPlayer(AABB{1.f, 1.f, T - 2.f, T - 2.f})); // the cell it started in
        CHECK(findsPlayer(AABB{pos->x - 1.f, pos->y - 1.f, 2.f, 2.f}));
    }

    TEST_CASE("after a fixed step the index holds a moved creature at its new box")
    {
        Fixture f;
        const float T = f.config.tileSize;
        const EntityID creature = f.registry.create();
        f.registry.add<PositionComponent>(creature, T * 0.5f, T);
        f.registry.add<VelocityComponent>(creature);
        f.registry.add<DirectionComponent>(creature);
        f.registry.add<MovementStateComponent>(creature);
        f.registry.add<CollisionComponent>(creature, 0.f, 0.f, 32.f, 32.f);
        f.registry.add<ActorIntentComponent>(creature);
        f.registry.add<FreeMovementComponent>(creature, 1.5f * T * 60.f, 1.f); // 1.5 tiles per step
        auto &ai = f.registry.add<WanderAIComponent>(creature);
        ai.state = CreatureState::Moving; // heading for a target 3 tiles right
        ai.targetX = T * 3.5f;
        ai.targetY = T;

        f.scheduler.runFrame(f.ctx, frame(1));

        const auto *pos = f.registry.get<PositionComponent>(creature);
        REQUIRE(pos->x > T * 1.5f); // left its starting cell
        auto findsCreature = [&](const AABB &box)
        { return f.spatial.query(box, [&](EntityID id) { return id == creature; }); };
        CHECK_FALSE(findsCreature(AABB{1.f, 1.f, T - 2.f, T - 2.f}));
        CHECK(findsCreature(AABB{pos->x - 1.f, pos->y - 1.f, 2.f, 2.f}));
    }

    TEST_CASE("EvolutionCheck waits for a running battle, then shows the pending evolution")
    {
        Fixture f;
        const EntityID wild = f.readyToFight(); // the player fights
        Registry &registry = f.registry;
        const AssetHandle<Species> seed = f.assets->handle<Species>("seed"); // evolves at 7 (mediumSlow)
        registry.get<CreatureComponent>(f.player)->species = seed;
        registry.get<CreatureComponent>(f.player)->level = 6;
        registry.add<ExperienceComponent>(f.player, Experience::at(Growth::MediumSlow, 6));
        (void)f.progression.grant(f.player, f.progression.toNextLevel(f.player));
        REQUIRE(f.progression.isPending(f.player));

        f.scheduler.runFrame(f.ctx, frame(1));
        CHECK(f.presenter.evolutions.empty()); // the battle runs

        f.events.publish(MapLoaded{"start", f.player, f.camera}); // ends the battle without an outcome
        f.events.dispatch();
        REQUIRE_FALSE(f.battles.isRunning());
        f.scheduler.runFrame(f.ctx, frame(1));
        REQUIRE(f.presenter.evolutions.size() == 1);
        CHECK(f.presenter.evolutions[0].entity == f.player);
        (void)wild;
    }
}

} // namespace pokemon_rpg
