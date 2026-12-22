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
#include "TestBattleStage.h"
#include "TestEvents.h"
#include "TestPresenter.h"
#include "TestSession.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CameraComponent.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/DirectionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/VelocityComponent.h"
#include "engine/ecs/systems/AnimationSystem.h"
#include "engine/physics/SpatialIndex.h"
#include "engine/time/FrameTime.h"
#include "engine/utility/Random.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/domain/battle/BattleDirector.h"
#include "pokemon_rpg/domain/capture/CaptureService.h"
#include "pokemon_rpg/domain/interaction/InteractionDirector.h"
#include "pokemon_rpg/domain/interaction/InteractionFlags.h"
#include "pokemon_rpg/domain/health/HealthService.h"
#include "pokemon_rpg/domain/inventory/InventoryService.h"
#include "pokemon_rpg/domain/party/PartyService.h"
#include "pokemon_rpg/domain/progression/EvolutionService.h"
#include "pokemon_rpg/domain/progression/ProgressionService.h"
#include "pokemon_rpg/content/metadata/Species.h"
#include "pokemon_rpg/ecs/battle/Experience.h"
#include "pokemon_rpg/events/InteractionEvents.h"
#include "pokemon_rpg/events/WorldEvents.h"
#include "pokemon_rpg/ecs/battle/ExperienceComponent.h"
#include "pokemon_rpg/content/metadata/MoveMetadata.h"
#include "pokemon_rpg/ecs/actor/ActionComponent.h"
#include "pokemon_rpg/ecs/actor/ActorAction.h"
#include "pokemon_rpg/ecs/actor/ActorIntentComponent.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"
#include "pokemon_rpg/ecs/battle/CreatureComponent.h"
#include "pokemon_rpg/ecs/battle/DashState.h"
#include "pokemon_rpg/ecs/battle/HealthBarComponent.h"
#include "pokemon_rpg/ecs/battle/MovesetComponent.h"
#include "pokemon_rpg/ecs/battle/StatsComponent.h"
#include "pokemon_rpg/ecs/battle/WaveComponent.h"
#include "pokemon_rpg/ecs/battle/WildComponent.h"
#include "pokemon_rpg/ecs/graphics/CastEffectComponent.h"
#include "pokemon_rpg/ecs/health/HealthComponent.h"
#include "pokemon_rpg/ecs/battle/MoveHit.h"
#include "pokemon_rpg/ecs/lifetime/LifetimeComponent.h"
#include "pokemon_rpg/ecs/movement/FreeMovementComponent.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"
#include "pokemon_rpg/ecs/movement/MovementStateComponent.h"
#include "pokemon_rpg/ecs/npc/WanderAIComponent.h"
#include "pokemon_rpg/ecs/interaction/InteractableComponent.h"
#include "pokemon_rpg/ecs/presence/Presence.h"
#include "pokemon_rpg/session/SessionNavigation.h"
#include "pokemon_rpg/session/SessionSchedule.h"
#include "pokemon_rpg/world/Map.h"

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
using engine::SpatialIndex;
using engine::Stage;
using engine::Vec2f;
using engine::VelocityComponent;

namespace
{
    using Names = std::vector<std::string_view>;

    FrameTime frame(int fixedSteps); // below

    struct Fixture
    {
        std::unique_ptr<AssetDatabase> assets = TestAssets::makeAssets({"scripts", "creatures", "evolution"}); // items, moves, seed -> sprout
        Registry registry;
        GameConfig config;
        Map map{4, 4, config.tileSize};
        ActorIntentComponent intent; // the session's frame bridge (ctx.intent)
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
        TestBattleStage stage;
        BattleDirector battles{registry, health, *assets, events, random, config, stage};
        InteractionDirector interactions{registry, *assets, events, inventory, battles, presenter, flags};
        EvolutionService evolution{registry, health, *assets, events, [](EntityID, const std::string &) {}};
        ProgressionService progression{registry, health, evolution, presenter, *assets, events, config};
        PartyService party{registry, health, progression, *assets, events, [](EntityID, const std::string &) {}};
        TestSession content; // for its prefabs: nothing is thrown here
        CaptureService capture{registry, inventory, party, battles, content.content.prefabs, events, config};
        std::vector<MoveHit> hits;
        SpatialIndex spatial;
        SessionNavigation navigation{map, registry, spatial};
        SessionContext ctx{registry, map,    navigation, spatial,   intent,    player, camera,      events,
                           config,   random, animation,  grant,     changeMap, hits,        battles, interactions,
                           progression, capture, *assets};
        SessionScheduler scheduler;
        std::vector<SessionSystem> systems = buildSessionSchedule(scheduler);

        Fixture() { config.battle.ending = 0.f; } // a battle ends with the last faint

        // The systems that run in exactly `modes`, in order.
        Names systemsOf(RunsIn modes) const
        {
            Names names;
            for (const SessionSystem &system : systems)
                if (system.runsIn == modes)
                    names.emplace_back(system.name);
            return names;
        }

        // Something to press E at, in the player's reach. Not runnable: the director ignores the request.
        EntityID signAtPlayer()
        {
            const PositionComponent at = *registry.get<PositionComponent>(player);
            const EntityID sign = registry.create();
            registry.add<PositionComponent>(sign, at.x - 10.f, at.y);
            registry.add<CollisionComponent>(sign, -8.f, -16.f, 16.f, 16.f);
            registry.add<InteractableComponent>(sign, "unknown");
            return sign;
        }

        // Runs one step with E pressed; how many requests it published.
        std::size_t requestsOfPress()
        {
            intent.interact = true;
            step();
            return TestEvents::drain<InteractionRequested>(events).size();
        }

        void step() { scheduler.runFrame(ctx, frame(1)); }

        // A creature with a 16 x 16 box at (x, y), its bottom centre.
        EntityID creature(float x, float y)
        {
            const EntityID id = registry.create();
            registry.add<PositionComponent>(id, x, y);
            registry.add<CollisionComponent>(id, -8.f, -16.f, 16.f, 16.f);
            registry.add<CreatureComponent>(id);
            registry.add<ActionComponent>(id); // the creature spawn's (D94)
            registry.add<ActorIntentComponent>(id); // every mover's (D94)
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
                REQUIRE(battles.start({player, {wild}}, {}).ok());
            return wild;
        }

        // Presses the attack key of `slot`, aimed at `aim`.
        void pressAttack(std::size_t slot, Vec2f aim)
        {
            intent.attack = AttackRequest{slot, aim};
        }

        // `id`'s intent, looked up each time (another add to the pool may move it).
        ActorIntentComponent &intentOf(EntityID id) { return *registry.get<ActorIntentComponent>(id); }

        bool dashing() const { return ActorAction::motion<DashState>(registry.get<ActionComponent>(player)) != nullptr; }
        float cooldown() const { return registry.get<CombatantComponent>(player)->cooldowns[0]; }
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
              Names{"SpatialIndex", "PlayerIntent", "PlayerMovement", "Swarm", "CreatureAI", "BattleAI", "KeepClear", "AIMovement", "BattleAftermath", "BattleCommands", "MoveMotion", "Wave", "Projectile", "Burst", "Cone", "CastEffect", "BattleResolve", "Direction", "VelocityIntegration", "ThrowBall", "ThrownBall", "DropBounce", "ItemPickup",
                    "Warp", "InteractionDetect", "TouchDetect", "ProximityDetect", "Lifetime", "ConsumeInputPresses"});
        CHECK(f.scheduler.order(Stage::Update) == Names{"InteractionDirector"});
        CHECK(f.scheduler.order(Stage::PostUpdate) ==
              Names{"EvolutionCheck", "MovementAnimation", "HealthBar", "FloatingText", "MoveEffect"});
        CHECK(f.scheduler.order(Stage::Presentation) == Names{"Animation", "OneShotAnimation", "Camera"});
        CHECK(f.scheduler.size() == 38);
    }

    TEST_CASE("the table says in which modes each system runs, and only seven do under an overlay (D198)")
    {
        Fixture f;
        CHECK(f.systems.size() == f.scheduler.size());
        CHECK(f.systemsOf(RunsIn::World) ==
              Names{"SpatialIndex", "PlayerIntent", "PlayerMovement", "Swarm", "CreatureAI", "AIMovement", "Direction",
                    "VelocityIntegration", "ThrowBall", "ItemPickup", "Warp", "TouchDetect", "ProximityDetect",
                    "ConsumeInputPresses", "InteractionDirector", "MovementAnimation", "Animation", "Camera"});
        CHECK(f.systemsOf(RunsIn::Battle) ==
              Names{"BattleAI", "KeepClear", "BattleCommands", "MoveMotion", "Wave", "Projectile", "Burst", "Cone", "CastEffect",
                    "BattleResolve", "HealthBar"});
        CHECK(f.systemsOf(RunsIn::Exploration) == Names{"InteractionDetect", "EvolutionCheck"});

        CHECK(f.systemsOf(RunsIn::World | RunsIn::Overlay) ==
              Names{"ThrownBall", "DropBounce", "Lifetime", "FloatingText", "MoveEffect"});
        CHECK(f.systemsOf(RunsIn::Exploration | RunsIn::Overlay) == Names{"BattleAftermath"});
        CHECK(f.systemsOf(RunsIn::Overlay) == Names{"OneShotAnimation"});
        Names underOverlay;
        for (const SessionSystem &system : f.systems)
            if (contains(system.runsIn, RunsIn::Overlay))
                underOverlay.emplace_back(system.name);
        CHECK(underOverlay == Names{"BattleAftermath", "ThrownBall", "DropBounce", "Lifetime", "FloatingText", "MoveEffect",
                                    "OneShotAnimation"});
    }

    TEST_CASE("without a battle none of the battle's systems run, and in one none of exploration's (D184)")
    {
        Fixture f;
        const EntityID wild = f.readyToFight(false);
        f.signAtPlayer();
        const EntityID hurt = f.creature(f.config.tileSize * 3.5f, f.config.tileSize * 3.5f); // a bystander, at full HP
        f.registry.add<HealthBarComponent>(hurt).shown = 0.5f;
        const auto shown = [&] { return f.registry.get<HealthBarComponent>(hurt)->shown; };
        f.hits.push_back(MoveHit{f.player, wild, {}}); // no move: the director would drop it

        CHECK(f.requestsOfPress() == 1); // InteractionDetect
        CHECK(f.hits.size() == 1);       // no BattleResolve
        CHECK(shown() == 0.5f);          // no HealthBar

        REQUIRE(f.battles.start({f.player, {wild}}, {}).ok());
        CHECK(f.requestsOfPress() == 0);
        CHECK(f.hits.empty());
        CHECK(shown() > 0.5f);
        CHECK(f.battles.isRunning());
    }

    TEST_CASE("under an overlay neither exploration's, the battle's nor the world's systems run (D198)")
    {
        Fixture f;
        const EntityID wild = f.readyToFight(false);
        f.signAtPlayer();
        const EntityID hurt = f.creature(f.config.tileSize * 3.5f, f.config.tileSize * 3.5f);
        f.registry.add<HealthBarComponent>(hurt).shown = 0.5f;
        f.hits.push_back(MoveHit{f.player, wild, {}});
        const EntityID shot = f.registry.create();
        f.registry.add<LifetimeComponent>(shot).remainingSeconds = 1.5f / 60.f;

        f.ctx.underOverlay = true;
        CHECK(f.requestsOfPress() == 0);                                   // no InteractionDetect
        CHECK(f.intent.interact);                                          // no ConsumeInputPresses
        CHECK_FALSE(f.intentOf(f.player).interact);                        // no PlayerIntent
        CHECK(f.hits.size() == 1);                                         // no BattleResolve
        CHECK(f.registry.get<HealthBarComponent>(hurt)->shown == 0.5f);    // no HealthBar
        CHECK(f.registry.alive(shot));
        f.step();
        CHECK_FALSE(f.registry.alive(shot)); // Lifetime, by its fixed steps

        f.ctx.underOverlay = false;
        f.step();
        CHECK(TestEvents::drain<InteractionRequested>(f.events).size() == 1); // the press that waited
        CHECK_FALSE(f.intent.interact);
    }

    TEST_CASE("a wanderer leaves the battle's circle, in its Ending too, but nothing turns it in a venue's field (D181)")
    {
        for (const bool venue : {false, true})
        {
            CAPTURE(venue);
            Fixture f;
            const float T = f.config.tileSize;
            f.config.battle.fade = 0.25f;
            f.config.battle.ending = 10.f;
            const EntityID wild = f.readyToFight(false);
            const EntityID bystander = f.creature(T * 1.5f, T * 3.f); // beside the two, in the circle
            f.registry.add<VelocityComponent>(bystander);
            f.registry.add<DirectionComponent>(bystander);
            f.registry.add<MovementStateComponent>(bystander);
            f.registry.add<FreeMovementComponent>(bystander, 60.f, 1.f);
            f.registry.add<WanderAIComponent>(bystander).stateTimer = 1000.f;
            const auto x = [&] { return f.registry.get<PositionComponent>(bystander)->x; };

            BattleSetup setup{f.player, {wild}};
            if (venue)
                setup.venue = BattleVenue{BattleArea::rectangle({{0.f, 0.f}, {4 * T, 4 * T}}), {}, {}};
            REQUIRE(f.battles.start(setup, {}).ok());
            for (int i = 0; i < 40; ++i) // past the Intro's 0.5 s
                f.step();
            REQUIRE(f.battles.phase() == BattlePhase::Fighting);
            REQUIRE(f.battles.atVenue() == venue);
            const float inFight = x();
            CHECK((inFight > T * 1.5f) == !venue);

            f.registry.get<HealthComponent>(wild)->currentHP = 0;
            f.step();
            REQUIRE(f.battles.phase() == BattlePhase::Ending);
            const float before = x();
            f.step();
            CHECK((x() > before) == !venue);
        }
    }

    TEST_CASE("a battle that ends in a step leaves the rest of it to exploration - the next one ends what was in the air (D184)")
    {
        Fixture f;
        const float T = f.config.tileSize;
        const EntityID wild = f.readyToFight(false);
        f.signAtPlayer();
        REQUIRE(f.battles.start({f.player, {wild}}, {}).ok());
        f.step();

        const EntityID wave = f.registry.create();
        f.registry.add<PositionComponent>(wave, T, T);
        WaveComponent &added = f.registry.add<WaveComponent>(wave);
        added.attacker = f.player;
        added.move = f.assets->handle<MoveMetadata>("tackle"); // it has no art
        const EntityID cast = f.registry.create();
        f.registry.add<CastEffectComponent>(cast, CastEffectComponent{f.player});

        f.config.battle.fleeDistance = 1.f; // the other is 2 tiles away: fled, which has no Ending
        CHECK(f.requestsOfPress() == 1); // it ended in BattleCommands, before InteractionDetect
        REQUIRE_FALSE(f.battles.isRunning());
        CHECK(f.registry.alive(wave)); // after BattleCommands, where the battle's systems are, nothing ran
        CHECK(f.registry.alive(cast));

        f.step(); // BattleAftermath
        CHECK_FALSE(f.registry.alive(wave));
        CHECK_FALSE(f.registry.alive(cast));
    }

    TEST_CASE("every system tolerates a registry with no player or camera")
    {
        Fixture f;
        f.intent.move = {1.f, 0.f};
        f.intent.interact = true;
        CHECK_NOTHROW(f.scheduler.runFrame(f.ctx, frame(3)));
        CHECK(f.events.pendingCount() == 0);
    }

    TEST_CASE("presses are cleared after a fixed step and kept when the frame has none")
    {
        Fixture f;
        f.intent.interact = true;
        f.intent.jump = true;
        f.intent.attack = AttackRequest{};
        f.intent.move = {0.f, 1.f};

        f.scheduler.runFrame(f.ctx, frame(0));
        CHECK(f.intent.interact);
        CHECK(f.intent.jump);
        CHECK(f.intent.attack.has_value());

        f.scheduler.runFrame(f.ctx, frame(2));
        CHECK_FALSE(f.intent.interact);
        CHECK_FALSE(f.intent.jump);
        CHECK_FALSE(f.intent.attack.has_value());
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
        CHECK(f.intent.attack.has_value());

        f.scheduler.runFrame(f.ctx, frame(1));
        CHECK(f.dashing());
        CHECK(f.cooldown() == doctest::Approx(0.8f)); // Tackle's: set in this step
        CHECK_FALSE(f.intent.attack.has_value());
        CHECK_FALSE(f.intentOf(f.player).attack.has_value());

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

    TEST_CASE("in a field that fits the view the camera rests on its middle, in the map - in a larger one it follows the player (D152)")
    {
        Fixture f;
        const float T = f.config.tileSize;
        const EntityID other = f.readyToFight(false); // the player at (0.5, 2) tiles, the map 4 x 4
        f.camera = f.registry.create();
        CameraComponent &added = f.registry.add<CameraComponent>(f.camera);
        added.viewWidth = 2.f * T;
        added.viewHeight = 2.f * T;
        const auto centre = [&]
        {
            const auto *cam = f.registry.get<CameraComponent>(f.camera);
            return Vec2f{cam->centerX, cam->centerY};
        };
        const auto runUntil = [&](auto done)
        {
            for (int i = 0; i < 600 && !done(); ++i)
                f.scheduler.runFrame(f.ctx, frame(1));
            return done();
        };
        const Vec2f onPlayer{T, 2.f * T}; // the view keeps a tile from the map's left edge

        struct Case
        {
            const char *name;
            engine::FloatRect field;
            Vec2f inField;
        };
        const Case cases[] = {
            {"as wide as the view", {{T, 1.5f * T}, {2.f * T, T}}, {2.f * T, 2.f * T}},
            {"in the map's corner", {{0.f, 0.f}, {2.f * T, T}}, {T, T}}, // its middle is half a tile higher
            {"wider than the view", {{T, 0.f}, {2.5f * T, T}}, onPlayer},
            {"higher than the view", {{2.f * T, 0.f}, {T, 2.5f * T}}, onPlayer},
        };
        for (const Case &c : cases)
        {
            CAPTURE(c.name);
            f.registry.get<HealthComponent>(other)->currentHP = 19;
            BattleSetup setup{f.player, {other}};
            setup.venue = BattleVenue{BattleArea::rectangle(c.field), {}, {}};
            REQUIRE(f.battles.start(setup, {}).ok());
            f.scheduler.runFrame(f.ctx, frame(1));
            REQUIRE_FALSE(f.battles.atVenue());
            CHECK(centre() == onPlayer); // the screen is still fading

            REQUIRE(runUntil([&] { return f.battles.atVenue(); }));
            CHECK(centre() == c.inField); // in the same frame
            REQUIRE(runUntil([&] { return f.battles.phase() == BattlePhase::Fighting; }));
            CHECK(centre() == c.inField);

            f.registry.get<HealthComponent>(other)->currentHP = 0;
            REQUIRE(runUntil([&] { return f.battles.phase() == BattlePhase::Outro && !f.battles.atVenue(); }));
            CHECK(centre() == onPlayer);
            REQUIRE(runUntil([&] { return !f.battles.isRunning(); }));
        }
    }

    TEST_CASE("an attack press with no battle, or on an empty slot, does nothing and is dropped")
    {
        Fixture f;
        const float T = f.config.tileSize;
        const EntityID wild = f.readyToFight(false);
        f.pressAttack(0, {T * 2.5f, T * 2.f});
        CHECK_NOTHROW(f.scheduler.runFrame(f.ctx, frame(1)));
        CHECK_FALSE(f.dashing());
        CHECK_FALSE(f.intent.attack.has_value());
        CHECK_FALSE(f.registry.has<CombatantComponent>(f.player));

        REQUIRE(f.battles.start({f.player, {wild}}, {}).ok());
        for (std::size_t slot : {std::size_t{1}, std::size_t{3}})
        {
            f.pressAttack(slot, {T * 2.5f, T * 2.f});
            f.scheduler.runFrame(f.ctx, frame(1));
            CHECK_FALSE(f.dashing());
            CHECK(f.cooldown() == 0.f);
            CHECK_FALSE(f.intent.attack.has_value());
            CHECK_FALSE(f.intentOf(f.player).attack.has_value());
        }
    }

    TEST_CASE("an attack press refused on cooldown is kept and used in the step the cooldown runs out (D99)")
    {
        Fixture f;
        const float T = f.config.tileSize;
        f.readyToFight();
        f.registry.get<CombatantComponent>(f.player)->cooldowns[0] = 1.5f / 60.f; // half a step after this one
        f.pressAttack(0, {T * 2.5f, T * 2.f});

        f.scheduler.runFrame(f.ctx, frame(1));
        CHECK_FALSE(f.dashing());
        CHECK(f.cooldown() > 0.f);
        CHECK_FALSE(f.intent.attack.has_value()); // the press is gone from the intents...
        CHECK_FALSE(f.intentOf(f.player).attack.has_value());
        CHECK(f.registry.get<ActionComponent>(f.player)->kept.has_value()); // ...and kept by the director
        f.scheduler.runFrame(f.ctx, frame(1)); // no new press
        CHECK(f.dashing());
        CHECK(f.cooldown() == doctest::Approx(0.8f)); // Tackle's, from this step
        CHECK_FALSE(f.registry.get<ActionComponent>(f.player)->kept.has_value());
    }

    TEST_CASE("PlayerIntent copies the session's move, sprint and jump press to the player - every press lasts one step")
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
        f.intent.sprint = true;
        f.intent.jump = true;

        f.scheduler.runFrame(f.ctx, frame(1));

        const auto &intent = *f.registry.get<ActorIntentComponent>(f.player);
        CHECK(intent.move == Vec2f{0.f, -1.f}); // held: kept until the input changes
        CHECK(intent.sprint);
        CHECK(f.registry.get<VelocityComponent>(f.player)->vy == doctest::Approx(-120.f)); // moved by it, sprinting
        CHECK(f.registry.get<MovementStateComponent>(f.player)->current == MovementState::Sprinting);
        CHECK(f.registry.get<ElevationComponent>(f.player)->airborne()); // the press reached MovementSystem
        CHECK_FALSE(intent.jump); // and was cleared at the end of the step
        CHECK_FALSE(f.registry.get<ActorIntentComponent>(other)->jump);
        CHECK_FALSE(f.intent.jump);
    }

    TEST_CASE("PlayerIntent copies the interact and attack presses to the player - ConsumeInputPresses clears every intent's")
    {
        Fixture f;
        const float T = f.config.tileSize;
        const EntityID wild = f.readyToFight(false);
        const EntityID sign = f.registry.create(); // overlapping the player's box: in reach
        f.registry.add<PositionComponent>(sign, T * 0.5f - 10.f, T * 2.f);
        f.registry.add<CollisionComponent>(sign, -8.f, -16.f, 16.f, 16.f);
        f.registry.add<InteractableComponent>(sign, "unknown"); // not runnable: the director ignores it
        f.intentOf(wild).attack = AttackRequest{0, {}}; // an AI's presses, nobody else's to read
        f.intentOf(wild).interact = true;
        f.intent.interact = true;
        f.intent.attack = AttackRequest{1, {T, T}}; // no battle: dropped

        f.scheduler.runFrame(f.ctx, frame(1));

        const auto requests = TestEvents::drain<InteractionRequested>(f.events);
        REQUIRE(requests.size() == 1); // the player's press reached InteractionDetect
        CHECK(requests.front().actor == f.player);
        for (EntityID id : {f.player, wild})
        {
            CAPTURE(id.index);
            CHECK_FALSE(f.intentOf(id).interact);
            CHECK_FALSE(f.intentOf(id).attack.has_value());
        }
        CHECK_FALSE(f.intent.interact);
        CHECK_FALSE(f.intent.attack.has_value());

        f.scheduler.runFrame(f.ctx, frame(1)); // no new press: nothing more
        CHECK(TestEvents::drain<InteractionRequested>(f.events).empty());
    }

    TEST_CASE("a faint in BattleResolve puts the dasher back at its origin, indexed there, in that step (D104)")
    {
        Fixture f;
        const float T = f.config.tileSize;
        const EntityID wild = f.readyToFight();
        const StatsComponent stats{10, 10, 10, 10, 10, {}};
        for (EntityID id : {f.player, wild})
        {
            f.registry.get<CreatureComponent>(id)->species = f.assets->handle<Species>("bulbasaur");
            f.registry.get<CreatureComponent>(id)->level = 5;
            f.registry.add<StatsComponent>(id, stats);
        }
        f.registry.get<HealthComponent>(wild)->currentHP = 1; // the first hit faints it
        const Vec2f origin{T * 0.5f, T * 2.f};
        f.pressAttack(0, {T * 2.5f - 8.f, T * 2.f - 24.f});
        for (int i = 0; i < 120 && f.battles.isRunning(); ++i)
            f.scheduler.runFrame(f.ctx, frame(1));

        REQUIRE_FALSE(f.battles.isRunning()); // won by the hit, in BattleResolve
        CHECK_FALSE(f.dashing());
        const auto *pos = f.registry.get<PositionComponent>(f.player);
        CHECK(pos->x == origin.x);
        CHECK(pos->y == origin.y);
        CHECK(f.spatial.query(AABB{origin.x - 1.f, origin.y - 1.f, 2.f, 2.f},
                              [&](EntityID id) { return id == f.player; }));
    }

    TEST_CASE("a hurt player stands until BattleCommands runs its Hurt out, and walks from the next step (D105)")
    {
        Fixture f;
        f.readyToFight();
        f.registry.add<VelocityComponent>(f.player);
        f.registry.add<DirectionComponent>(f.player);
        f.registry.add<MovementStateComponent>(f.player);
        f.registry.add<FreeMovementComponent>(f.player, 60.f);
        f.registry.get<ActionComponent>(f.player)->state = Hurt{2.5f / 60.f}; // ends in its third step
        f.intent.move = {-1.f, 0.f};
        const float x = f.registry.get<PositionComponent>(f.player)->x;
        auto hurt = [&] { return ActorAction::isHurt(f.registry.get<ActionComponent>(f.player)); };

        f.scheduler.runFrame(f.ctx, frame(2));
        CHECK(hurt());
        f.scheduler.runFrame(f.ctx, frame(1)); // its third step: it ends in BattleCommands, after PlayerMovement
        CHECK_FALSE(hurt());
        CHECK(f.registry.get<PositionComponent>(f.player)->x == x);
        f.scheduler.runFrame(f.ctx, frame(1));
        CHECK(f.registry.get<PositionComponent>(f.player)->x < x);
    }

    TEST_CASE("who is hurt is pushed in its own turn, for as long as it is hurt, keeps its facing and is indexed where it ends (D240)")
    {
        Fixture f;
        const float T = f.config.tileSize;
        const EntityID wild = f.readyToFight();
        EntityID pushed{};
        SUBCASE("the player") { pushed = f.player; }
        SUBCASE("an opponent") { pushed = wild; }
        for (const EntityID id : {f.player, wild})
        {
            f.registry.add<VelocityComponent>(id);
            f.registry.add<DirectionComponent>(id, engine::Direction::UP);
            f.registry.add<MovementStateComponent>(id);
            f.registry.add<FreeMovementComponent>(id, 60.f);
        }
        auto *position = f.registry.get<PositionComponent>(pushed);
        const float edge = pushed == f.player ? T : T * 3.f; // its box ends 2 px short of this tile
        position->x = edge - 2.f;
        const float y = position->y;
        f.registry.get<ActionComponent>(pushed)->state = Hurt{2.5f / 60.f, {300.f, 0.f}}; // three steps of 5 px
        const auto x = [&] { return f.registry.get<PositionComponent>(pushed)->x; };

        f.step();
        CHECK(x() == doctest::Approx(edge + 3.f));
        CHECK(f.spatial.query(AABB{edge + 8.f, y - 8.f, 4.f, 4.f}, [&](EntityID id) { return id == pushed; }));
        f.step();
        CHECK(f.registry.get<DirectionComponent>(pushed)->facing == engine::Direction::UP);
        f.step();
        CHECK(x() == doctest::Approx(edge + 13.f));
        CHECK_FALSE(ActorAction::isHurt(f.registry.get<ActionComponent>(pushed)));
        if (pushed == f.player) // it asks for nothing: it stands
        {
            f.step();
            CHECK(x() == doctest::Approx(edge + 13.f));
        }
    }

    TEST_CASE("beaten opponents leave the index in the step they are destroyed, a reserve too, and the one that joins stays in it")
    {
        Fixture f;
        const float T = f.config.tileSize;
        const EntityID first = f.readyToFight(false);
        const EntityID second = f.creature(T * 1.5f, T * 3.5f);
        const EntityID third = f.creature(T * 2.5f, T * 3.5f);
        for (EntityID id : {first, second, third})
            f.registry.add<WildComponent>(id);
        REQUIRE(f.battles.start({f.player, {first, second, third}, 1}, {}).ok());
        f.registry.get<HealthComponent>(first)->currentHP = 0;
        f.registry.get<HealthComponent>(second)->currentHP = 0; // still in reserve
        f.scheduler.runFrame(f.ctx, frame(1));

        REQUIRE(f.battles.isRunning());
        CHECK_FALSE(f.registry.alive(first));
        CHECK_FALSE(f.registry.alive(second));
        CHECK_FALSE(f.spatial.contains(first));
        CHECK_FALSE(f.spatial.contains(second));
        CHECK(f.registry.has<CombatantComponent>(third));
        CHECK(f.spatial.contains(third));
        CHECK(f.spatial.contains(f.player));
    }

    TEST_CASE("three opponents and two in reserve for 60 s: never two in a move at once, each gets its turns")
    {
        Fixture f;
        const float T = f.config.tileSize;
        f.registry.destroy(f.readyToFight(false)); // only its player is needed
        std::vector<EntityID> birds;
        for (const Vec2f at : {Vec2f{2.5f, 1.f}, Vec2f{2.5f, 2.f}, Vec2f{2.5f, 3.f}, Vec2f{3.2f, 1.f}, Vec2f{3.2f, 3.f}})
        {
            const EntityID id = f.creature(at.x * T, at.y * T);
            f.registry.add<VelocityComponent>(id);
            f.registry.add<DirectionComponent>(id);
            f.registry.add<MovementStateComponent>(id);
            f.registry.add<FreeMovementComponent>(id, 60.f, 1.f);
            MovesetComponent &moves = f.registry.add<MovesetComponent>(id);
            moves.slots[0] = f.assets->handle<MoveMetadata>("tackle");
            moves.count = 1;
            birds.push_back(id);
        }
        REQUIRE(f.battles.start({f.player, birds, 3}, {}).ok());

        std::vector<int> moves(birds.size(), 0);
        std::vector<bool> busy(birds.size(), false);
        for (int step = 0; step < 60 * 60; ++step)
        {
            f.scheduler.runFrame(f.ctx, frame(1));
            int usingMoves = 0;
            for (std::size_t i = 0; i < birds.size(); ++i)
            {
                const bool now = ActorAction::usingMove(f.registry.get<ActionComponent>(birds[i])) != nullptr;
                usingMoves += now ? 1 : 0;
                moves[i] += now && !busy[i] ? 1 : 0;
                busy[i] = now;
            }
            REQUIRE(usingMoves <= 1);
        }
        REQUIRE(f.battles.isRunning()); // without species nobody is hurt
        for (std::size_t i = 0; i < 3; ++i)
        {
            CAPTURE(i);
            CHECK(moves[i] >= 5);
        }
        CHECK(moves[3] == 0);
        CHECK(moves[4] == 0);
    }

    TEST_CASE("in a battle's Intro, Ending and Outro nobody walks or attacks, whatever is pressed (D146, D186)")
    {
        Fixture f;
        const float T = f.config.tileSize;
        f.config.battle.fade = 0.25f;
        f.config.battle.ending = 0.5f; // as long as two fades
        const EntityID other = f.readyToFight(false);
        for (EntityID id : {f.player, other})
        {
            f.registry.add<VelocityComponent>(id);
            f.registry.add<DirectionComponent>(id);
            f.registry.add<MovementStateComponent>(id);
            f.registry.add<FreeMovementComponent>(id, 60.f, 1.f);
        }
        MovesetComponent tackle;
        tackle.slots[0] = f.assets->handle<MoveMetadata>("tackle");
        tackle.count = 1;
        f.registry.add<MovesetComponent>(other) = tackle;
        f.intentOf(other).move = {0.f, 1.f}; // where it was wandering to
        f.intent.move = {0.f, 1.f};
        BattleSetup setup{f.player, {other}};
        setup.venue = BattleVenue{BattleArea::rectangle({{0.f, 0.f}, {4 * T, 4 * T}}), {}, {}};
        REQUIRE(f.battles.start(setup, {}).ok());

        const auto at = [&](EntityID id)
        {
            const auto *pos = f.registry.get<PositionComponent>(id);
            return Vec2f{pos->x, pos->y};
        };
        // Runs `phase` out: nobody moves in a step that begins in it.
        const auto nobodyMoves = [&](BattlePhase phase)
        {
            REQUIRE(f.battles.phase() == phase);
            const Vec2f player = at(f.player);
            const Vec2f opponent = at(other);
            int steps = 0;
            for (; steps < 120 && f.battles.phase() == phase; ++steps)
            {
                f.pressAttack(0, opponent);
                f.scheduler.runFrame(f.ctx, frame(1));
                REQUIRE(at(f.player) == player);
                REQUIRE(at(other) == opponent);
                REQUIRE_FALSE(f.dashing());
            }
            CHECK(steps > 25); // 0.5 s: about 30
            CHECK(steps < 35);
        };

        nobodyMoves(BattlePhase::Intro);
        REQUIRE(f.battles.phase() == BattlePhase::Fighting);
        const Vec2f playerBefore = at(f.player);
        const Vec2f otherBefore = at(other);
        f.scheduler.runFrame(f.ctx, frame(6));
        CHECK(at(f.player).y > playerBefore.y); // it walks again
        CHECK(at(other).x < otherBefore.x);     // and the opponent comes closer: the player is to its left

        f.registry.get<HealthComponent>(f.player)->currentHP = 0;
        f.scheduler.runFrame(f.ctx, frame(1));
        nobodyMoves(BattlePhase::Ending);
        nobodyMoves(BattlePhase::Outro);
        CHECK_FALSE(f.battles.isRunning());
        CHECK(f.stage.calls == std::vector<std::string>{"enter", "leave"});
        f.scheduler.runFrame(f.ctx, frame(1));
        CHECK(f.registry.get<VelocityComponent>(f.player)->vy > 0.f);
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

    TEST_CASE("of two who want the same place the first in the step gets it: the player, then the wanderers in order")
    {
        Fixture f;
        const float T = f.config.tileSize;
        // A 32 x 32 body that moves 30 px a step.
        const auto mover = [&f, T](float x)
        {
            const EntityID id = f.registry.create();
            f.registry.add<PositionComponent>(id, x, T * 2.f);
            f.registry.add<VelocityComponent>(id);
            f.registry.add<DirectionComponent>(id);
            f.registry.add<MovementStateComponent>(id);
            f.registry.add<CollisionComponent>(id, 0.f, 0.f, 32.f, 32.f);
            f.registry.add<ActorIntentComponent>(id);
            f.registry.add<FreeMovementComponent>(id, 30.f * 60.f, 1.f);
            return id;
        };
        const auto wander = [&f, T](EntityID id, float targetX)
        {
            auto &ai = f.registry.add<WanderAIComponent>(id);
            ai.state = CreatureState::Moving;
            ai.targetX = targetX;
            ai.targetY = T * 2.f;
        };
        const auto x = [&f](EntityID id) { return f.registry.get<PositionComponent>(id)->x; };
        // 40 px between their boxes: room for one step, not for two.
        const EntityID left = mover(100.f);
        const EntityID right = mover(172.f);
        wander(right, 20.f);

        SUBCASE("the player and a wanderer")
        {
            f.player = left;
            f.intent.move = {1.f, 0.f};
        }
        SUBCASE("two wanderers") { wander(left, 400.f); }
        f.step();

        const EntityID first = f.player == left ? left : right; // the pool's order: right wanders first
        CHECK(x(left) == doctest::Approx(first == left ? 130.f : 100.f));
        CHECK(x(right) == doctest::Approx(first == left ? 172.f : 142.f));
    }

    TEST_CASE("one who is away sits out the whole schedule, and its ambush waits until the player has been away (D148)")
    {
        Fixture f;
        const float T = f.config.tileSize;
        f.player = f.creature(T * 0.5f, T * 2.f);
        const EntityID wild = f.creature(T * 2.5f, T * 2.f);
        f.registry.add<VelocityComponent>(wild);
        f.registry.add<DirectionComponent>(wild);
        f.registry.add<MovementStateComponent>(wild);
        f.registry.add<FreeMovementComponent>(wild, 60.f, 1.f);
        WanderAIComponent &walk = f.registry.add<WanderAIComponent>(wild);
        walk.state = CreatureState::Moving; // on its way to a place a tile to its right
        walk.targetX = T * 3.5f;
        walk.targetY = T * 2.f;
        // Not runnable: the director ignores the requests this test counts.
        f.registry.add<InteractableComponent>(wild).options.push_back(
            {"unknown", "", InteractableComponent::Trigger::Proximity, {}, T * 0.5f});
        const auto requestsAfter = [&](int steps)
        {
            f.scheduler.runFrame(f.ctx, frame(steps));
            return TestEvents::drain<InteractionRequested>(f.events).size();
        };
        const auto armed = [&] { return f.registry.get<InteractableComponent>(wild)->options[0].contact.armed; };
        const auto putPlayer = [&](float x, float y) { *f.registry.get<PositionComponent>(f.player) = {x, y}; };

        REQUIRE(requestsAfter(1) == 0);
        REQUIRE(armed());
        const PositionComponent was = *f.registry.get<PositionComponent>(wild);
        const float elapsed = f.registry.get<WanderAIComponent>(wild)->movingElapsed;
        REQUIRE(was.x > T * 2.5f); // it walks

        REQUIRE(Presence::leave(f.registry, f.spatial, wild));
        putPlayer(was.x, was.y); // right where it was
        CHECK(requestsAfter(60) == 0);
        CHECK_FALSE(f.registry.has<PositionComponent>(wild));
        CHECK_FALSE(f.spatial.contains(wild));
        CHECK(f.registry.get<HealthComponent>(wild)->currentHP == 19);
        const WanderAIComponent &held = *f.registry.get<WanderAIComponent>(wild);
        CHECK(held.state == CreatureState::Moving);
        CHECK(held.targetX == T * 3.5f);
        CHECK(held.movingElapsed == elapsed);

        REQUIRE(Presence::comeBack(f.registry, f.spatial, f.navigation, wild, T));
        const PositionComponent back = *f.registry.get<PositionComponent>(wild);
        CHECK(back.x == was.x); // both boxes are 16 x 16: up is the first of four equal ways out
        CHECK(back.y == was.y - 16.f);
        CHECK_FALSE(armed());
        CHECK(requestsAfter(10) == 0); // the player is beside it: no ambush
        CHECK_FALSE(armed());
        CHECK(f.registry.get<PositionComponent>(wild)->x > was.x); // it walks on

        putPlayer(T * 0.5f, T * 2.f);
        CHECK(requestsAfter(1) == 0);
        CHECK(armed());
        const PositionComponent now = *f.registry.get<PositionComponent>(wild);
        putPlayer(now.x - 40.f, now.y);
        CHECK(requestsAfter(1) == 1);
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
