// Tests for GameSession (pokemon_rpg/session/GameSession.h), on the scenes "start"
// and "second" of fixtures/session/ (see TestSession.h), with the evolving
// species "larva" -> "moth" and their forms.
#include <doctest/doctest.h>

#include <cmath>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "TestEvents.h"
#include "TestPresenter.h"
#include "TestSession.h"
#include "engine/ecs/components/CameraComponent.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/DirectionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/SpriteFrameComponent.h"
#include "engine/ecs/components/VelocityComponent.h"
#include "engine/physics/Boxes.h"
#include "engine/time/FrameTime.h"
#include "engine/utility/EngineExceptions.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/ecs/actor/ActionComponent.h"
#include "pokemon_rpg/ecs/actor/ActorAction.h"
#include "pokemon_rpg/ecs/actor/ActorIntentComponent.h"
#include "pokemon_rpg/ecs/battle/BattleAIComponent.h"
#include "pokemon_rpg/ecs/battle/BurstComponent.h"
#include "pokemon_rpg/ecs/battle/ConeComponent.h"
#include "pokemon_rpg/ecs/battle/ProjectileComponent.h"
#include "pokemon_rpg/ecs/battle/WaveComponent.h"
#include "pokemon_rpg/ecs/graphics/FaintEffect.h"
#include "pokemon_rpg/ecs/graphics/OneShotEffect.h"
#include "pokemon_rpg/ecs/lifetime/LifetimeComponent.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"
#include "pokemon_rpg/content/metadata/MoveMetadata.h"
#include "pokemon_rpg/content/metadata/Species.h"
#include "pokemon_rpg/ecs/battle/CreatureComponent.h"
#include "pokemon_rpg/ecs/battle/CreatureRecord.h"
#include "pokemon_rpg/ecs/battle/DashState.h"
#include "pokemon_rpg/ecs/battle/Experience.h"
#include "pokemon_rpg/ecs/battle/ExperienceComponent.h"
#include "pokemon_rpg/ecs/battle/MovesetComponent.h"
#include "pokemon_rpg/ecs/battle/ReserveComponent.h"
#include "pokemon_rpg/ecs/battle/StatsComponent.h"
#include "pokemon_rpg/events/BattleEvents.h"
#include "pokemon_rpg/events/InteractionEvents.h"
#include "pokemon_rpg/events/InventoryEvents.h"
#include "pokemon_rpg/events/ProgressionEvents.h"
#include "pokemon_rpg/events/WorldEvents.h"
#include "pokemon_rpg/ecs/battle/HealthBarComponent.h"
#include "pokemon_rpg/ecs/battle/WildComponent.h"
#include "pokemon_rpg/ecs/animation/FloatingTextSystem.h"
#include "pokemon_rpg/ecs/graphics/TextRenderComponent.h"
#include "pokemon_rpg/ecs/interaction/DropBounce.h"
#include "pokemon_rpg/ecs/interaction/DroppedComponent.h"
#include "pokemon_rpg/ecs/interaction/InteractableComponent.h"
#include "pokemon_rpg/ecs/interaction/WarpComponent.h"
#include "pokemon_rpg/ecs/interaction/WorldItemComponent.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"
#include "pokemon_rpg/ecs/movement/FreeMovementComponent.h"
#include "pokemon_rpg/ecs/movement/MovementStateComponent.h"
#include "pokemon_rpg/ecs/npc/SwarmComponent.h"
#include "pokemon_rpg/ecs/npc/WanderAIComponent.h"
#include "pokemon_rpg/ecs/health/HealthComponent.h"
#include "pokemon_rpg/session/GameSession.h"

namespace pokemon_rpg
{
using engine::AABB;
using engine::AssetDatabase;
using engine::CameraComponent;
using engine::CameraView;
using engine::CollisionComponent;
using engine::Color;
using engine::DirectionComponent;
using engine::EngineException;
using engine::EntityID;
using engine::EventBus;
using engine::FrameTime;
using engine::PositionComponent;
using engine::Registry;
using engine::Stage;
using engine::Subscription;
using engine::Vec2f;
using engine::VelocityComponent;
namespace Boxes = engine::Boxes;

namespace
{
    constexpr const char *kStart = "start";
    constexpr const char *kSecond = "second";
    constexpr SpawnPoint kSpawn{640.f, 384.f}; // the default spawn of "start", its centre

    GameConfig testConfig()
    {
        GameConfig config;
        config.tileSize = TestSession::kTileSize; // "start" is 1280x768, larger than the 1024x576 camera view
        config.battle.ending = 0.f; // a battle ends with the last faint, but for an effect that is seen
        return config;
    }

    // A frame of `dt` seconds that runs `fixedSteps` simulation steps of 1/60 s.
    FrameTime frame(double dt, int fixedSteps = 1)
    {
        FrameTime ft;
        ft.dt = dt;
        ft.fixedDt = 1.0 / 60.0;
        ft.fixedSteps = fixedSteps;
        return ft;
    }

    float playerX(GameSession &session)
    {
        return session.world().registry().get<PositionComponent>(session.player())->x;
    }

    struct Fixture
    {
        TestSession loaded{TestSession::kEvolutions};
        EventBus events;
        GameConfig config = testConfig();
        TestPresenter presenter; // outlives the session, as GameplayState's does

        SessionDeps deps()
        {
            return SessionDeps{loaded.assets, events, config, loaded.random, presenter, presenter, loaded.content};
        }

        std::unique_ptr<GameSession> makeSession()
        {
            return std::make_unique<GameSession>(deps(), kStart);
        }

        template <typename E>
        std::vector<E> drain() { return TestEvents::drain<E>(events); }
    };

    // Adds an entity with a box that doesn't block, `dx` px right of the player.
    EntityID spawnRightOfPlayer(GameSession &session, float dx, float size)
    {
        Registry &registry = session.world().registry();
        const auto *pos = registry.get<PositionComponent>(session.player());
        REQUIRE(pos != nullptr);
        EntityID id = registry.create();
        registry.add<PositionComponent>(id, pos->x + dx, pos->y);
        registry.add<CollisionComponent>(id, 0.f, 0.f, size, size, false);
        return id;
    }

    // Ticks with `input` until `done()` or `maxTicks` ticks; the ticks it took.
    template <typename Done>
    int tickUntil(GameSession &session, EventBus &events, const ActorIntentComponent &input, Done done,
                  int maxTicks = 120)
    {
        int ticks = 0;
        while (!done() && ticks < maxTicks)
        {
            session.tick(frame(1.0 / 60.0), input);
            events.dispatch();
            ++ticks;
        }
        return ticks;
    }

    ActorIntentComponent walking(float x, float y)
    {
        ActorIntentComponent input;
        input.move = {x, y};
        return input;
    }

    // Adds an entity at the player's position (overlapping its box).
    EntityID spawnAtPlayer(GameSession &session)
    {
        Registry &registry = session.world().registry();
        const auto *pos = registry.get<PositionComponent>(session.player());
        REQUIRE(pos != nullptr);
        EntityID id = registry.create();
        registry.add<PositionComponent>(id, pos->x, pos->y);
        return id;
    }

    // A wild creature on the player that offers battleThenGift on a press, and
    // makes the player a creature too (the fixture's player prefab isn't one).
    // It wanders: Idle with no time left, so it would pick a target at once.
    EntityID spawnOpponent(GameSession &session)
    {
        Registry &registry = session.world().registry();
        registry.add<CreatureComponent>(session.player());
        registry.add<ActionComponent>(session.player()); // the creature spawn's (D94)
        EntityID id = spawnAtPlayer(session);
        registry.add<CollisionComponent>(id, -8.f, -16.f, 16.f, 16.f, false);
        registry.add<InteractableComponent>(id, "battleThenGift").targetKey = "start/wild";
        registry.add<CreatureComponent>(id);
        registry.add<ActionComponent>(id);
        registry.add<WildComponent>(id);
        registry.add<HealthComponent>(id, 19, 19);
        registry.add<VelocityComponent>(id);
        registry.add<DirectionComponent>(id);
        registry.add<MovementStateComponent>(id);
        registry.add<ActorIntentComponent>(id); // what "wander" adds (D94, D97)
        registry.add<FreeMovementComponent>(id, 60.f, 1.f);
        registry.add<WanderAIComponent>(id);
        return id;
    }

    // A Pokemon that wanders, `dx` px right of the player, idle for long; its body blocks.
    EntityID spawnBystander(GameSession &session, float dx)
    {
        Registry &registry = session.world().registry();
        const PositionComponent at = *registry.get<PositionComponent>(session.player());
        const EntityID id = registry.create();
        registry.add<PositionComponent>(id, at.x + dx, at.y);
        registry.add<CollisionComponent>(id, -8.f, -16.f, 16.f, 16.f);
        registry.add<ElevationComponent>(id);
        registry.add<VelocityComponent>(id);
        registry.add<DirectionComponent>(id);
        registry.add<MovementStateComponent>(id);
        registry.add<ActorIntentComponent>(id);
        registry.add<FreeMovementComponent>(id, 60.f, 1.f);
        registry.add<WanderAIComponent>(id).stateTimer = 1000.f;
        return id;
    }

    // `id` gets a sprite, so it is seen fainting (FaintEffect).
    void draw(Registry &registry, EntityID id)
    {
        registry.add<engine::SpriteAssetComponent>(id, "no_set", engine::RenderLayer::Characters);
        registry.add<engine::SpriteFrameComponent>(id, "still", "still.png", engine::IntRect{{0, 0}, {16, 16}}, 16);
    }

    // Puts `target` (spawnOpponent's) and three more wild creatures, one, two
    // and three tiles above the player, in a swarm led by the nearest of the
    // three. Returns the target, the leader, then the other two.
    std::vector<EntityID> spawnFlock(GameSession &session, EntityID target, std::optional<std::size_t> fightAtOnce)
    {
        Registry &registry = session.world().registry();
        const PositionComponent player = *registry.get<PositionComponent>(session.player());
        std::vector<EntityID> birds{target};
        for (int i = 1; i <= 3; ++i)
        {
            const EntityID id = registry.create();
            registry.add<PositionComponent>(id, player.x, player.y - static_cast<float>(i * TestSession::kTileSize));
            registry.add<CollisionComponent>(id, -8.f, -16.f, 16.f, 16.f, false);
            registry.add<CreatureComponent>(id);
            registry.add<ActionComponent>(id);
            registry.add<WildComponent>(id);
            registry.add<HealthComponent>(id, 19, 19);
            registry.add<VelocityComponent>(id);
            registry.add<DirectionComponent>(id);
            registry.add<MovementStateComponent>(id);
            registry.add<ActorIntentComponent>(id);
            registry.add<FreeMovementComponent>(id, 60.f, 1.f);
            registry.add<WanderAIComponent>(id).stateTimer = 100.f; // it stays where it is until the battle
            birds.push_back(id);
        }
        const EntityID swarm = registry.create();
        registry.add<PositionComponent>(swarm, player.x, player.y);
        SwarmComponent flock;
        flock.leader = birds[1];
        flock.members = {birds[3], birds[0], birds[2]};
        flock.spread = flock.roam.x = flock.roam.y = 10.f * TestSession::kTileSize; // nobody is called
        flock.focus = {player.x, player.y};
        flock.fightAtOnce = fightAtOnce;
        registry.add<SwarmComponent>(swarm, flock);
        for (EntityID id : birds)
            registry.add<SwarmMemberComponent>(id, swarm);
        return birds;
    }

    // Gives both sides of a battle what a hit needs (a species and stats, as
    // the creature component would), and the player Tackle in slot 0.
    void armForBattle(GameSession &session, const AssetDatabase &assets, EntityID opponent)
    {
        Registry &registry = session.world().registry();
        for (EntityID id : {session.player(), opponent})
        {
            CreatureComponent *creature = registry.get<CreatureComponent>(id);
            REQUIRE(creature != nullptr);
            creature->species = assets.handle<Species>("bulbasaur");
            creature->level = 5;
            registry.add<StatsComponent>(id, StatsComponent{10, 10, 10, 10, 10, {}});
        }
        MovesetComponent &moves = registry.add<MovesetComponent>(session.player());
        moves.slots[0] = assets.handle<MoveMetadata>("tackle");
        moves.count = 1;
    }

    // A larva at level 5 as the player, and a moth at level 9 that knows Tackle and
    // Ember and waits in its team. A moth's box is twice a larva's.
    void makeTeam(GameSession &session, const AssetDatabase &assets)
    {
        CreatureRecord::make(assets, assets.handle<Species>("larva"), 5)
            .putOn(session.world().registry(), session.player());
        CreatureRecord moth = CreatureRecord::make(assets, assets.handle<Species>("moth"), 9);
        moth.moves.slots[1] = assets.handle<MoveMetadata>("ember");
        moth.moves.count = 2;
        moth.moves.lastUsed = 1;
        REQUIRE(session.party().add(session.player(), moth));
    }

    // Whether `id` is dashing (its action's motion).
    bool dashing(const Registry &registry, EntityID id)
    {
        return ActorAction::motion<DashState>(registry.get<ActionComponent>(id)) != nullptr;
    }

    // The centre of `id`'s collision box: where a dash aims from (resolve puts
    // the box at x - w/2 + offsetX, y - h + offsetY).
    Vec2f boxCentre(const Registry &registry, EntityID id)
    {
        const auto *pos = registry.get<PositionComponent>(id);
        const auto *box = registry.get<CollisionComponent>(id);
        REQUIRE(pos != nullptr);
        REQUIRE(box != nullptr);
        const AABB b = box->resolve(pos->x, pos->y);
        return {b.x + b.width / 2.f, b.y + b.height / 2.f};
    }

    ActorIntentComponent attacking(std::size_t slot, Vec2f aim)
    {
        ActorIntentComponent input;
        input.attack = AttackRequest{slot, aim};
        return input;
    }

    // Presses interact for one tick and delivers the request.
    void pressInteract(GameSession &session, EventBus &events)
    {
        ActorIntentComponent press;
        press.interact = true;
        session.tick(frame(1.0 / 60.0), press);
        events.dispatch();
    }
}

TEST_SUITE("GameSession")
{
    TEST_CASE("construction enters the scene and spawns the player, and the camera centred on it")
    {
        Fixture f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();

        CHECK(session->sceneId() == kStart);
        CHECK(session->activeMap().getWidth() == 20);
        CHECK(session->activeMap().getHeight() == 12);
        CHECK(session->activeMap().getTileSize() == f.config.tileSize);

        REQUIRE(registry.alive(session->player()));
        const auto *pos = registry.get<PositionComponent>(session->player());
        REQUIRE(pos != nullptr);
        CHECK(pos->x == kSpawn.x);
        CHECK(pos->y == kSpawn.y);
        CHECK(registry.get<CollisionComponent>(session->player()) != nullptr);

        REQUIRE(registry.alive(session->camera()));
        const auto *cam = registry.get<CameraComponent>(session->camera());
        REQUIRE(cam != nullptr);
        CHECK(cam->followTarget == session->player());
        CHECK(cam->viewWidth == f.config.cameraViewWidth());
        CHECK(cam->viewHeight == f.config.cameraViewHeight());
        CHECK(cam->centerX == kSpawn.x); // centred before the first tick
        CHECK(cam->centerY == kSpawn.y);
    }

    TEST_CASE("an unknown start scene or spawn throws EngineException from the constructor")
    {
        Fixture f;
        CHECK_THROWS_AS(GameSession(f.deps(), "nowhere"), EngineException);
        CHECK_THROWS_AS(GameSession(f.deps(), kStart, "nowhere"), EngineException);
    }

    TEST_CASE("tick moves the player, and the camera follows in the same tick")
    {
        Fixture f;
        auto session = f.makeSession();
        ActorIntentComponent input;
        input.move = {1.f, 0.f};

        session->tick(frame(1.0 / 60.0), input);

        Registry &registry = session->world().registry();
        const auto *pos = registry.get<PositionComponent>(session->player());
        const auto *cam = registry.get<CameraComponent>(session->camera());
        REQUIRE(pos != nullptr);
        REQUIRE(cam != nullptr);
        CHECK(pos->x > kSpawn.x);
        CHECK(pos->y == kSpawn.y);
        CHECK(cam->centerX == pos->x); // camera runs after movement
        CHECK(cam->centerY == pos->y);
    }

    TEST_CASE("the last steer counts, and a tick without one goes on by it")
    {
        Fixture f;
        auto session = f.makeSession();

        session->steer(walking(-1.f, 0.f));
        session->steer(walking(1.f, 0.f));
        CHECK(playerX(*session) == kSpawn.x); // steering runs nothing
        session->tick(frame(1.0 / 60.0));
        const float first = playerX(*session);
        CHECK(first > kSpawn.x);

        session->tick(frame(1.0 / 60.0)); // still held
        const float second = playerX(*session);
        CHECK(second > first);

        session->steer(ActorIntentComponent{});
        session->tick(frame(1.0 / 60.0));
        CHECK(playerX(*session) == second);
    }

    TEST_CASE("a press steered in a frame without a fixed step is kept for the next one, and used once")
    {
        Fixture f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();
        EntityID sign = spawnAtPlayer(*session);
        registry.add<InteractableComponent>(sign, "giftPotion").targetKey = "start/sign";
        registry.add<CollisionComponent>(sign, -8.f, -16.f, 16.f, 16.f, false);
        int requests = 0;
        Subscription sub = f.events.subscribe<InteractionRequested>([&](const InteractionRequested &) { ++requests; });

        ActorIntentComponent press;
        press.interact = true;
        session->steer(press);
        session->tick(frame(1.0 / 240.0, 0));
        f.events.dispatch();
        CHECK(requests == 0);

        session->steer(ActorIntentComponent{}); // the key is no longer pressed
        session->tick(frame(1.0 / 60.0));
        f.events.dispatch();
        CHECK(requests == 1);

        session->tick(frame(1.0 / 60.0)); // no new steer: a press isn't held
        f.events.dispatch();
        CHECK(requests == 1);
    }

    TEST_CASE("a later attack steered before the next fixed step replaces the earlier one")
    {
        Fixture f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();
        const EntityID wild = spawnOpponent(*session);
        pressInteract(*session, f.events);
        REQUIRE(session->battles().isRunning());
        armForBattle(*session, f.loaded.assets, wild);
        registry.get<PositionComponent>(wild)->x += 96.f; // in Tackle's range (3 tiles)
        const Vec2f target = boxCentre(registry, wild);

        session->steer(attacking(1, target)); // an empty slot
        session->steer(attacking(0, target));
        session->steer(ActorIntentComponent{}); // no attack: the last one stays
        session->tick(frame(1.0 / 60.0));
        CHECK(dashing(registry, session->player()));
    }

    TEST_CASE("cameraView is the camera entity's, after a tick and a map change, and nothing without a camera")
    {
        Fixture f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();
        const auto checkView = [&]
        {
            const auto *cam = registry.get<CameraComponent>(session->camera());
            REQUIRE(cam != nullptr);
            const std::optional<CameraView> view = session->cameraView();
            REQUIRE(view.has_value());
            CHECK(view->centerX == cam->centerX);
            CHECK(view->centerY == cam->centerY);
            CHECK(view->viewWidth == cam->viewWidth);
            CHECK(view->viewHeight == cam->viewHeight);
        };
        checkView(); // before the first tick
        CHECK(session->cameraView()->centerX == kSpawn.x);

        session->steer(walking(1.f, 0.f));
        const float before = session->cameraView()->centerX;
        CHECK(before == kSpawn.x); // steering doesn't move it
        session->tick(frame(1.0 / 60.0));
        checkView();
        const float after = session->cameraView()->centerX;
        CHECK(after > before);

        session->tickUnderOverlay(frame(0.5, 30)); // under a dialogue: the view stays
        CHECK(session->cameraView()->centerX == after);

        session->requestMapChange(kSecond);
        session->tick(frame(1.0 / 60.0));
        REQUIRE(session->sceneId() == kSecond);
        checkView();

        registry.destroy(session->camera());
        CHECK_FALSE(session->cameraView().has_value());
    }

    TEST_CASE("an item under the player is granted during tick and leaves the world")
    {
        Fixture f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();
        EntityID item = spawnAtPlayer(*session);
        registry.add<WorldItemComponent>(item, "potion", 2);
        registry.add<CollisionComponent>(item, -8.f, -16.f, 16.f, 16.f, false);

        session->tick(frame(1.0 / 60.0), ActorIntentComponent{});

        CHECK(session->inventory().count(session->player(), "potion") == 2);
        CHECK_FALSE(registry.alive(item));
        const auto picked = f.drain<ItemGranted>();
        REQUIRE(picked.size() == 1);
        CHECK(picked[0].owner == session->player());
        CHECK(picked[0].quantity == 2);
    }

    TEST_CASE("interact next to an interactable publishes InteractionRequested during tick")
    {
        Fixture f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();
        EntityID sign = spawnAtPlayer(*session);
        registry.add<InteractableComponent>(sign, "giftPotion").targetKey = "start/sign";
        registry.add<CollisionComponent>(sign, -8.f, -16.f, 16.f, 16.f, false);

        ActorIntentComponent input;
        input.interact = true;
        session->tick(frame(1.0 / 60.0), input);

        const auto requests = f.drain<InteractionRequested>();
        REQUIRE(requests.size() == 1);
        CHECK(requests[0].actor == session->player());
        REQUIRE(requests[0].candidates.size() == 1);
        CHECK(requests[0].candidates[0].target == sign);
        CHECK(requests[0].candidates[0].interactionId == "giftPotion");
        CHECK(requests[0].candidates[0].targetKey == "start/sign");
    }

    TEST_CASE("itemGrant grants into the session's inventory")
    {
        Fixture f;
        auto session = f.makeSession();
        const ItemGrantFn grant = session->itemGrant();

        CHECK(grant(session->player(), "potion", 3));
        CHECK(session->inventory().count(session->player(), "potion") == 3);
        CHECK_FALSE(grant(session->player(), "potion", 0)); // refused, not thrown
        CHECK(session->inventory().count(session->player(), "potion") == 3);
    }

    TEST_CASE("a requested map change is applied at the end of the next tick, after its systems ran")
    {
        Fixture f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();
        EntityID stray = spawnAtPlayer(*session);
        EntityID item = spawnAtPlayer(*session);
        registry.add<WorldItemComponent>(item, "potion", 2);
        registry.add<CollisionComponent>(item, -8.f, -16.f, 16.f, 16.f, false);
        const EntityID oldPlayer = session->player();

        session->requestMapChange(kSecond, "corner");
        CHECK(session->mapChangePending());
        CHECK(session->sceneId() == kStart); // nothing changes until tick
        CHECK(registry.alive(stray));

        std::vector<ItemGranted> granted;
        std::vector<MapLoaded> loaded;
        Subscription grantedSub = f.events.subscribe<ItemGranted>([&](const ItemGranted &e) { granted.push_back(e); });
        Subscription loadedSub = f.events.subscribe<MapLoaded>([&](const MapLoaded &e) { loaded.push_back(e); });
        ActorIntentComponent input;
        input.move = {1.f, 0.f};
        session->tick(frame(1.0 / 60.0), input);
        f.events.dispatch();

        // The systems ran on the old map: the pickup was granted to the old player...
        REQUIRE(granted.size() == 1);
        CHECK(granted[0].owner == oldPlayer);
        // ...then the map was replaced.
        CHECK_FALSE(session->mapChangePending());
        CHECK(session->sceneId() == kSecond);
        CHECK(session->activeMap().getWidth() == 10);
        CHECK(session->activeMap().getHeight() == 8);
        CHECK_FALSE(registry.alive(stray)); // registry.clear() ran
        CHECK_FALSE(registry.alive(oldPlayer));
        REQUIRE(registry.alive(session->player()));
        const auto *pos = registry.get<PositionComponent>(session->player());
        REQUIRE(pos != nullptr);
        CHECK(pos->x == 100.f); // at the requested spawn, not moved: movement ran before the load
        CHECK(pos->y == 100.f);
        REQUIRE(loaded.size() == 1);
    }

    TEST_CASE("MapLoaded carries the new scene id, player and camera, and the camera follows the new player")
    {
        Fixture f;
        auto session = f.makeSession();
        const EntityID oldPlayer = session->player();
        const EntityID oldCamera = session->camera();

        session->requestMapChange(kSecond, "corner");
        session->tick(frame(1.0 / 60.0), ActorIntentComponent{});
        const auto loaded = f.drain<MapLoaded>();

        REQUIRE(loaded.size() == 1);
        CHECK(loaded[0].sceneId == kSecond);
        CHECK(loaded[0].player == session->player());
        CHECK(loaded[0].camera == session->camera());
        CHECK(loaded[0].player != oldPlayer);
        CHECK(loaded[0].camera != oldCamera);

        Registry &registry = session->world().registry();
        REQUIRE(registry.alive(session->camera()));
        const auto *cam = registry.get<CameraComponent>(session->camera());
        REQUIRE(cam != nullptr);
        CHECK(cam->followTarget == session->player());

        // Ticking after the reload uses the new ids (the systems' context sees them).
        ActorIntentComponent input;
        input.move = {1.f, 0.f};
        session->tick(frame(1.0 / 60.0), input);
        CHECK(playerX(*session) > 100.f);
        CHECK(cam->centerX == 320.f); // "second" (640x512) is smaller than the view: centred on the world
        CHECK(cam->centerY == 256.f);
        CHECK(f.drain<MapLoaded>().empty()); // one change, one event
    }

    TEST_CASE("the player appears at the named spawn, or at the scene's default")
    {
        Fixture f;
        GameSession session(f.deps(), kStart, "sign"); // [2, 3] in tiles
        const auto checkAt = [&](float x, float y)
        {
            const auto *pos = session.world().registry().get<PositionComponent>(session.player());
            REQUIRE(pos != nullptr);
            CHECK(pos->x == x);
            CHECK(pos->y == y);
        };
        checkAt(128.f, 192.f);

        session.requestMapChange(kSecond);
        session.tick(frame(1.0 / 60.0, 0), ActorIntentComponent{});
        checkAt(96.f, 160.f);

        session.requestMapChange(kSecond, "corner");
        session.tick(frame(1.0 / 60.0, 0), ActorIntentComponent{});
        checkAt(100.f, 100.f);
    }

    TEST_CASE("a map change keeps the player's inventory and health")
    {
        Fixture f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();
        const ItemGrantFn grant = session->itemGrant();
        REQUIRE(grant(session->player(), "potion", 3));
        auto *health = registry.get<HealthComponent>(session->player());
        REQUIRE(health != nullptr);
        health->currentHP = 40;
        const int maxHP = health->maxHP;

        session->requestMapChange(kSecond);
        session->tick(frame(1.0 / 60.0), ActorIntentComponent{});

        CHECK(session->inventory().count(session->player(), "potion") == 3);
        health = registry.get<HealthComponent>(session->player());
        REQUIRE(health != nullptr);
        CHECK(health->currentHP == 40);
        CHECK(health->maxHP == maxHP);

        // The service still works against the same registry with the new id.
        CHECK(grant(session->player(), "potion", 1));
        CHECK(session->inventory().count(session->player(), "potion") == 4);
    }

    TEST_CASE("a map change keeps the player's level, exp and stats")
    {
        Fixture f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();
        registry.add<CreatureComponent>(session->player(), f.loaded.assets.handle<Species>("bulbasaur"), 8);
        registry.add<ExperienceComponent>(session->player(), 600);
        registry.add<StatsComponent>(session->player(), 11, 12, 13, 14, 15);

        session->requestMapChange(kSecond);
        session->tick(frame(1.0 / 60.0), ActorIntentComponent{});

        const auto *creature = registry.get<CreatureComponent>(session->player());
        REQUIRE(creature != nullptr);
        CHECK(creature->species == f.loaded.assets.handle<Species>("bulbasaur"));
        CHECK(creature->level == 8);
        REQUIRE(registry.has<ExperienceComponent>(session->player()));
        CHECK(registry.get<ExperienceComponent>(session->player())->exp == 600);
        REQUIRE(registry.has<StatsComponent>(session->player()));
        CHECK(registry.get<StatsComponent>(session->player())->speed == 15);
    }

    TEST_CASE("a map change keeps the team: who leads, with its form and moves, and who waits (WP07)")
    {
        Fixture f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();
        makeTeam(*session, f.loaded.assets);
        registry.get<HealthComponent>(session->player())->currentHP = 7;
        const EntityID before = session->player();
        REQUIRE(session->changeLeader(0));
        CHECK(session->player() == before); // the same entity, so the camera and the rest go on
        CHECK(registry.get<CollisionComponent>(before)->width == 32.f);

        session->requestMapChange(kSecond);
        session->tick(frame(1.0 / 60.0), ActorIntentComponent{});
        const EntityID player = session->player();
        REQUIRE(player != before);
        CHECK(registry.get<CreatureComponent>(player)->species == f.loaded.assets.handle<Species>("moth"));
        CHECK(registry.get<CreatureComponent>(player)->level == 9);
        CHECK(registry.get<CollisionComponent>(player)->width == 32.f); // the moth form, not the prefab's 16
        const auto *moves = registry.get<MovesetComponent>(player);
        REQUIRE(moves != nullptr);
        REQUIRE(moves->count == 2);
        CHECK(moves->slots[1] == f.loaded.assets.handle<MoveMetadata>("ember"));
        CHECK(moves->lastUsed == 1);
        REQUIRE(session->party().others(player).size() == 1);
        const CreatureRecord &waits = session->party().others(player)[0];
        CHECK(waits.creature.species == f.loaded.assets.handle<Species>("larva"));
        CHECK(waits.health.currentHP == 7);

        REQUIRE(session->changeLeader(0));
        CHECK(registry.get<CollisionComponent>(player)->width == 16.f);
        CHECK(registry.get<HealthComponent>(player)->currentHP == 7);
    }

    TEST_CASE("a larger leader is moved out of what it would stand in, and can walk (WP07)")
    {
        Fixture f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();
        makeTeam(*session, f.loaded.assets);
        // As with an evolution, below: clear of the larva, not of the moth.
        const EntityID rock = registry.create();
        registry.add<PositionComponent>(rock, 608.f, 346.f);
        registry.add<CollisionComponent>(rock, 0.f, 0.f, 16.f, 16.f);
        session->tick(frame(1.0 / 60.0), ActorIntentComponent{}); // indexes the rock

        REQUIRE(session->changeLeader(0));
        CHECK(playerX(*session) == 648.f);
        session->tick(frame(1.0 / 60.0), walking(1.f, 0.f));
        CHECK(playerX(*session) > 648.f);
    }

    TEST_CASE("the leader stays while a script or a battle runs (WP07)")
    {
        Fixture f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();
        const auto leads = [&](const char *species)
        {
            return registry.get<CreatureComponent>(session->player())->species ==
                   f.loaded.assets.handle<Species>(species);
        };

        SUBCASE("a script")
        {
            makeTeam(*session, f.loaded.assets);
            const EntityID sign = spawnAtPlayer(*session);
            registry.add<InteractableComponent>(sign, "dialogueThenGift"); // two dialogues
            registry.add<CollisionComponent>(sign, -8.f, -16.f, 16.f, 16.f, false);
            pressInteract(*session, f.events);
            REQUIRE(session->interactions().isRunning());
            const auto led = session->changeLeader(0);
            REQUIRE_FALSE(led.ok());
            CHECK(led.error() == LeadError::InScript);
            CHECK(leads("larva"));
            REQUIRE(f.presenter.finishDialogue());
            session->tick(frame(1.0 / 60.0), ActorIntentComponent{});
            REQUIRE(f.presenter.finishDialogue());
        }
        SUBCASE("a battle")
        {
            const EntityID wild = spawnOpponent(*session);
            makeTeam(*session, f.loaded.assets); // after spawnOpponent, which makes the player a bare creature
            pressInteract(*session, f.events);
            REQUIRE(session->battles().isRunning());
            const auto led = session->changeLeader(0);
            REQUIRE_FALSE(led.ok());
            CHECK(led.error() == LeadError::InBattle);
            CHECK(leads("larva"));
            registry.get<HealthComponent>(wild)->currentHP = 0;
            session->tick(frame(1.0 / 60.0), ActorIntentComponent{});
            REQUIRE(f.presenter.finishDialogue()); // "You won!"
        }
        REQUIRE_FALSE(session->battles().isRunning());
        REQUIRE_FALSE(session->interactions().isRunning());
        CHECK(session->changeLeader(0));
        CHECK(leads("moth"));
    }

    TEST_CASE("a jump press takes the player off the ground, and a map change mid-jump arrives grounded and Ready")
    {
        Fixture f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();
        // The fixture's player isn't a creature; a creature has an elevation.
        registry.add<CreatureComponent>(session->player(), f.loaded.assets.handle<Species>("bulbasaur"), 5);
        registry.add<ElevationComponent>(session->player());

        ActorIntentComponent jump;
        jump.jump = true;
        session->tick(frame(1.0 / 60.0), jump);
        session->tick(frame(1.0 / 60.0), ActorIntentComponent{});
        const auto *elevation = registry.get<ElevationComponent>(session->player());
        REQUIRE(elevation != nullptr);
        CHECK(elevation->airborne());
        CHECK(elevation->z > 0.f);

        session->requestMapChange(kSecond);
        session->tick(frame(1.0 / 60.0), ActorIntentComponent{});
        elevation = registry.get<ElevationComponent>(session->player());
        REQUIRE(elevation != nullptr); // it carried a creature, so it has one
        CHECK(elevation->grounded());
        CHECK(elevation->z == 0.f);
        CHECK(elevation->recovery == 0.f);
        const auto *action = registry.get<ActionComponent>(session->player());
        REQUIRE(action != nullptr); // a carried creature gets one (D94); it isn't carried
        CHECK(std::holds_alternative<Ready>(action->state));
    }

    TEST_CASE("an evolution waits for the running script, then the presenter's commit gives the player its "
              "evolved species and form")
    {
        Fixture f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();
        const EntityID player = session->player();
        registry.add<CreatureComponent>(player, f.loaded.assets.handle<Species>("larva"), 6); // evolves at 7
        registry.add<ExperienceComponent>(player, Experience::at(Growth::MediumFast, 6));

        EntityID sign = spawnAtPlayer(*session);
        registry.add<InteractableComponent>(sign, "dialogueThenGift"); // two dialogues
        registry.add<CollisionComponent>(sign, -8.f, -16.f, 16.f, 16.f, false);
        ActorIntentComponent press;
        press.interact = true;
        session->tick(frame(1.0 / 60.0), press);
        f.events.dispatch();
        REQUIRE(session->interactions().isRunning());

        (void)session->progression().grant(player, session->progression().toNextLevel(player)); // a win
        REQUIRE(registry.get<CreatureComponent>(player)->level == 7);
        session->tick(frame(1.0 / 60.0), ActorIntentComponent{});
        CHECK(f.presenter.evolutions.empty());
        REQUIRE(f.presenter.finishDialogue());
        session->tick(frame(1.0 / 60.0), ActorIntentComponent{});
        CHECK(f.presenter.evolutions.empty()); // the second dialogue is open
        REQUIRE(f.presenter.finishDialogue());
        REQUIRE_FALSE(session->interactions().isRunning());

        session->tick(frame(1.0 / 60.0), ActorIntentComponent{});
        REQUIRE(f.presenter.evolutions.size() == 1);
        CHECK(f.presenter.evolutions[0].intoName == "Moth");
        REQUIRE(f.presenter.finishEvolution());
        CHECK(registry.get<CreatureComponent>(player)->species == f.loaded.assets.handle<Species>("moth"));
        CHECK(registry.get<CreatureComponent>(player)->level == 7);
        const CollisionComponent collider = *registry.get<CollisionComponent>(player); // forms/moth: half a tile
        CHECK(collider.width == 32.f);
        CHECK(collider.offsetY == -32.f);
        CHECK(f.drain<Evolved>().size() == 1);

        session->tick(frame(1.0 / 60.0), ActorIntentComponent{});
        CHECK(f.presenter.evolutions.size() == 1); // once
    }

    TEST_CASE("an evolved player is still evolved, with its form, after a map change")
    {
        Fixture f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();
        registry.add<CreatureComponent>(session->player(), f.loaded.assets.handle<Species>("larva"), 6);
        registry.add<ExperienceComponent>(session->player(), Experience::at(Growth::MediumFast, 6));
        (void)session->progression().grant(session->player(), session->progression().toNextLevel(session->player()));
        session->tick(frame(1.0 / 60.0), ActorIntentComponent{});
        REQUIRE(f.presenter.finishEvolution());

        session->requestMapChange(kSecond);
        session->tick(frame(1.0 / 60.0), ActorIntentComponent{});

        const EntityID player = session->player();
        REQUIRE(registry.has<CreatureComponent>(player));
        CHECK(registry.get<CreatureComponent>(player)->species == f.loaded.assets.handle<Species>("moth"));
        CHECK(registry.get<CollisionComponent>(player)->width == 32.f); // the moth form, not the prefab's 16
    }

    TEST_CASE("an evolved form whose collider overlaps a solid moves to the nearest free spot and can walk")
    {
        Fixture f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();
        // The player stands at (640, 384). A collider box is centred on x with its
        // bottom at y, then moved by its offset: larva (-8 px, -16 px), 16 px wide:
        // x 624-640, y 352-368; moth (-16 px, -32 px), 32 px wide: x 608-640, y 320-352.
        const EntityID player = session->player();
        registry.add<CreatureComponent>(player, f.loaded.assets.handle<Species>("larva"), 6);
        registry.add<ExperienceComponent>(player, Experience::at(Growth::MediumFast, 6));
        const EntityID rock = registry.create(); // x 600-616, y 330-346: clear of the larva, not of the moth
        registry.add<PositionComponent>(rock, 608.f, 346.f);
        registry.add<CollisionComponent>(rock, 0.f, 0.f, 16.f, 16.f);

        (void)session->progression().grant(player, session->progression().toNextLevel(player));
        session->tick(frame(1.0 / 60.0), ActorIntentComponent{}); // indexes the rock, shows the evolution
        REQUIRE(f.presenter.finishEvolution());

        // Out of the rock: 8 px right (the moth box starts where the rock ends),
        // 22 px up, 26 px down or 40 px left. The shortest wins.
        const PositionComponent moved = *registry.get<PositionComponent>(player);
        CHECK(moved.x == 648.f);
        CHECK(moved.y == 384.f);

        session->tick(frame(1.0 / 60.0), walking(1.f, 0.f));
        CHECK(playerX(*session) > 648.f);
    }

    TEST_CASE("an unconsumed interact press is dropped by a map change")
    {
        Fixture f;
        auto session = f.makeSession();

        ActorIntentComponent press;
        press.interact = true;
        session->requestMapChange(kSecond);
        session->tick(frame(1.0 / 120.0, 0), press); // no fixed step: the press is still pending

        Registry &registry = session->world().registry();
        EntityID sign = spawnAtPlayer(*session);
        registry.add<InteractableComponent>(sign, "giftPotion");
        registry.add<CollisionComponent>(sign, -8.f, -16.f, 16.f, 16.f, false);
        session->tick(frame(1.0 / 60.0, 1), ActorIntentComponent{});

        CHECK(f.drain<InteractionRequested>().empty());
    }

    TEST_CASE("the last map change requested before a tick wins")
    {
        Fixture f;
        auto session = f.makeSession();
        session->requestMapChange(kSecond);
        session->requestMapChange(kStart);
        session->tick(frame(1.0 / 60.0, 0), ActorIntentComponent{});

        const auto loaded = f.drain<MapLoaded>();
        REQUIRE(loaded.size() == 1);
        CHECK(loaded[0].sceneId == kStart);
        CHECK(session->activeMap().getWidth() == 20);
    }

    TEST_CASE("an unknown scene or spawn throws from the tick that applies it, before anything changes, and is not retried")
    {
        Fixture f;
        auto session = f.makeSession();
        const EntityID player = session->player();
        SUBCASE("scene") { session->requestMapChange("nowhere"); }
        SUBCASE("spawn") { session->requestMapChange(kSecond, "nowhere"); }
        CHECK_THROWS_AS(session->tick(frame(1.0 / 60.0), ActorIntentComponent{}), EngineException);

        CHECK_FALSE(session->mapChangePending());
        const GameSession &readOnly = *session; // the const world() renderers use
        CHECK(readOnly.world().registry().alive(player));
        CHECK(session->activeMap().getWidth() == 20);
        CHECK(session->sceneId() == kStart);
    }

    TEST_CASE("the session's director runs a requested script, and its Wait steps advance with tick")
    {
        Fixture f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();
        EntityID sign = spawnAtPlayer(*session);
        registry.add<InteractableComponent>(sign, "waitThenGift"); // waits 0.5 s, then grants a potion
        registry.add<CollisionComponent>(sign, -8.f, -16.f, 16.f, 16.f, false);

        ActorIntentComponent press;
        press.interact = true;
        session->tick(frame(1.0 / 60.0), press);
        f.events.dispatch(); // onFrameEnd: the director starts the script
        REQUIRE(session->interactions().isRunning());

        session->tick(frame(0.3, 0), ActorIntentComponent{}); // the Update stage runs without a fixed step
        CHECK(session->inventory().count(session->player(), "potion") == 0);
        session->tick(frame(0.3, 0), ActorIntentComponent{});
        CHECK(session->inventory().count(session->player(), "potion") == 1);
        CHECK_FALSE(session->interactions().isRunning());
    }

    TEST_CASE("a script's dialogue goes through the presenter from SessionDeps")
    {
        Fixture f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();
        EntityID sign = spawnAtPlayer(*session);
        registry.add<InteractableComponent>(sign, "dialogueThenGift");
        registry.add<CollisionComponent>(sign, -8.f, -16.f, 16.f, 16.f, false);

        ActorIntentComponent press;
        press.interact = true;
        session->tick(frame(1.0 / 60.0), press);
        f.events.dispatch();
        REQUIRE(f.presenter.dialogues == std::vector<std::string>{"Take this."});

        REQUIRE(f.presenter.finishDialogue());
        CHECK(session->inventory().count(session->player(), "potion") == 1);
        CHECK(f.presenter.dialogues.size() == 2);
    }

    TEST_CASE("a map change aborts the running script")
    {
        Fixture f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();
        EntityID sign = spawnAtPlayer(*session);
        registry.add<InteractableComponent>(sign, "dialogueThenGift");
        registry.add<CollisionComponent>(sign, -8.f, -16.f, 16.f, 16.f, false);
        ActorIntentComponent press;
        press.interact = true;
        session->tick(frame(1.0 / 60.0), press);
        f.events.dispatch();
        REQUIRE(session->interactions().isRunning());

        session->requestMapChange(kSecond);
        session->tick(frame(1.0 / 60.0), ActorIntentComponent{});
        f.events.dispatch(); // MapLoaded
        CHECK_FALSE(session->interactions().isRunning());

        REQUIRE(f.presenter.finishDialogue()); // the open dialogue closes
        CHECK(f.presenter.dialogues.size() == 1);
        CHECK(session->inventory().count(session->player(), "potion") == 0);
    }

    // D6: the gift works once per target, also after leaving the scene and
    // coming back (the target is respawned with a new EntityID).
    TEST_CASE("a completed one-shot stays completed after a map change and back")
    {
        Fixture f;
        GameSession session(f.deps(), kStart, "sign"); // on "gift_sign", which starts giftPotion
        auto interact = [&]
        {
            ActorIntentComponent press;
            press.interact = true;
            session.tick(frame(1.0 / 60.0), press);
            f.events.dispatch();
        };
        auto changeMap = [&](const char *sceneId, const char *spawn)
        {
            session.requestMapChange(sceneId, spawn);
            session.tick(frame(1.0 / 60.0), ActorIntentComponent{});
            f.events.dispatch();
        };

        interact();
        CHECK(session.inventory().count(session.player(), "potion") == 1);
        interact(); // E again on the same target: nothing
        CHECK(session.inventory().count(session.player(), "potion") == 1);

        changeMap(kSecond, "default");
        changeMap(kStart, "sign");
        interact();
        CHECK(session.inventory().count(session.player(), "potion") == 1); // carried over, not granted again
        CHECK(session.interactionFlags().completed("start/gift_sign", "giftPotion"));
    }

    // S22 "done when": an item with an interaction effect starts its script.
    TEST_CASE("using an item with an interaction effect runs its script through the session's director")
    {
        Fixture f;
        auto session = f.makeSession();
        const EntityID player = session->player();
        REQUIRE(session->inventory().grant(player, "giftBox", 1).ok()); // starts giftPotion
        f.events.dispatch();

        REQUIRE(session->inventory().use(player, "giftBox").ok());
        f.events.dispatch(); // onFrameEnd: the director runs the requested script

        CHECK(session->inventory().count(player, "giftBox") == 0);
        CHECK(session->inventory().count(player, "potion") == 1);
        CHECK(session->interactionFlags().size() == 0); // item scripts are not one-shot per target
    }

    // Was a discovered issue in S13: the request carried the old player's id
    // and started the script before MapLoaded aborted it.
    TEST_CASE("an interact press in the tick that changes the map starts no script")
    {
        Fixture f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();
        EntityID sign = spawnAtPlayer(*session);
        registry.add<InteractableComponent>(sign, "dialogueThenGift");
        registry.add<CollisionComponent>(sign, -8.f, -16.f, 16.f, 16.f, false);

        ActorIntentComponent press;
        press.interact = true;
        session->requestMapChange(kSecond); // F5 and E in one frame
        session->tick(frame(1.0 / 60.0), press);
        f.events.dispatch();

        CHECK_FALSE(session->interactions().isRunning());
        CHECK(f.presenter.dialogues.empty());
    }

    TEST_CASE("player speed does not depend on the frame rate")
    {
        Fixture f60;
        Fixture f30;
        auto at60 = f60.makeSession();
        auto at30 = f30.makeSession();
        ActorIntentComponent input;
        input.move = {1.f, 0.f};

        for (int i = 0; i < 60; ++i)
            at60->tick(frame(1.0 / 60.0, 1), input); // 60 fps: one fixed step a frame
        for (int i = 0; i < 30; ++i)
            at30->tick(frame(1.0 / 30.0, 2), input); // 30 fps: two fixed steps a frame

        CHECK(playerX(*at60) > kSpawn.x);
        CHECK(playerX(*at30) == playerX(*at60));
        CHECK(playerX(*at60) == doctest::Approx(kSpawn.x + 128.f).epsilon(0.001)); // 1 s of walking
    }

    TEST_CASE("a frame without a fixed step moves nothing, and still updates the camera")
    {
        Fixture f;
        auto session = f.makeSession();
        ActorIntentComponent input;
        input.move = {1.f, 0.f};

        session->tick(frame(1.0 / 120.0, 0), input);

        CHECK(playerX(*session) == kSpawn.x);
        const auto *cam = session->world().registry().get<CameraComponent>(session->camera());
        CHECK(cam->centerX == kSpawn.x);
    }

    TEST_CASE("an interact press in a frame with no fixed step acts once, in the next step")
    {
        Fixture f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();
        EntityID sign = spawnAtPlayer(*session);
        registry.add<InteractableComponent>(sign, "giftPotion");
        registry.add<CollisionComponent>(sign, -8.f, -16.f, 16.f, 16.f, false);

        ActorIntentComponent press;
        press.interact = true;
        session->tick(frame(1.0 / 120.0, 0), press);
        CHECK(f.drain<InteractionRequested>().empty());

        session->tick(frame(1.0 / 30.0, 2), ActorIntentComponent{}); // two steps, one request
        CHECK(f.drain<InteractionRequested>().size() == 1);

        session->tick(frame(1.0 / 60.0, 1), ActorIntentComponent{});
        CHECK(f.drain<InteractionRequested>().empty());
    }

    TEST_CASE("the session's schedule is the shared session schedule")
    {
        Fixture f;
        auto session = f.makeSession();
        SessionScheduler expected;
        buildSessionSchedule(expected);
        for (Stage stage : {Stage::Input, Stage::FixedUpdate, Stage::Update, Stage::PostUpdate, Stage::Presentation})
            CHECK(session->schedule().order(stage) == expected.order(stage));
    }

    TEST_CASE("destroying a session and building another starts a fresh world")
    {
        Fixture f;
        auto first = f.makeSession();
        REQUIRE(first->itemGrant()(first->player(), "potion", 5));
        first->tick(frame(1.0 / 60.0), ActorIntentComponent{});
        first.reset(); // GameplayState::onExit

        auto second = f.makeSession(); // GameplayState::onEnter again
        Registry &registry = second->world().registry();
        CHECK(registry.alive(second->player()));
        CHECK(second->inventory().count(second->player(), "potion") == 0);
        CHECK(registry.get<CameraComponent>(second->camera())->followTarget == second->player());
    }

    TEST_CASE("walking into a warp enters its scene at its spawn, at the end of that tick")
    {
        Fixture f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();
        const EntityID warp = spawnRightOfPlayer(*session, 64.f, 64.f);
        registry.add<WarpComponent>(warp, kSecond, "corner");

        std::vector<MapLoaded> loaded;
        Subscription sub = f.events.subscribe<MapLoaded>([&](const MapLoaded &e) { loaded.push_back(e); });
        const int ticks = tickUntil(*session, f.events, walking(1.f, 0.f), [&] { return !loaded.empty(); });
        CHECK(ticks < 120);
        CHECK(session->sceneId() == kSecond);
        REQUIRE(loaded.size() == 1);
        CHECK(loaded[0].sceneId == kSecond);
        const auto *pos = registry.get<PositionComponent>(session->player());
        REQUIRE(pos != nullptr);
        CHECK(pos->x == 100.f); // "corner"
        CHECK(pos->y == 100.f);
    }

    // "corner" of "second" is on the warp "to_start".
    TEST_CASE("a player who arrives on a warp isn't sent on until they step off it and back on")
    {
        Fixture f;
        auto session = f.makeSession();
        session->requestMapChange(kSecond, "corner");
        session->tick(frame(1.0 / 60.0), ActorIntentComponent{});
        f.events.dispatch();
        REQUIRE(session->sceneId() == kSecond);

        for (int i = 0; i < 10; ++i)
            session->tick(frame(1.0 / 60.0), ActorIntentComponent{});
        CHECK(session->sceneId() == kSecond); // standing on it
        for (int i = 0; i < 30; ++i) // 64 px down: off the warp
            session->tick(frame(1.0 / 60.0), walking(0.f, 1.f));
        CHECK(session->sceneId() == kSecond);

        const int ticks =
            tickUntil(*session, f.events, walking(0.f, -1.f), [&] { return session->sceneId() == kStart; }, 60);
        CHECK(ticks < 60);
        CHECK(session->sceneId() == kStart);
        CHECK(playerX(*session) == kSpawn.x); // "to_start" names no spawn: the default
    }

    TEST_CASE("a warp entered while a script runs doesn't cut it short, and waits for the player to come back")
    {
        Fixture f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();
        EntityID sign = spawnAtPlayer(*session);
        registry.add<InteractableComponent>(sign, "waitThenGift"); // waits 0.5 s, then grants a potion
        registry.add<CollisionComponent>(sign, -8.f, -16.f, 16.f, 16.f, false);
        const EntityID warp = spawnRightOfPlayer(*session, 40.f, 32.f); // 24 px right of the player's box
        registry.add<WarpComponent>(warp, kSecond, "default");

        ActorIntentComponent press;
        press.interact = true;
        session->tick(frame(1.0 / 60.0), press);
        f.events.dispatch();
        REQUIRE(session->interactions().isRunning());

        for (int i = 0; i < 15; ++i) // 32 px right, 0.25 s: into the warp
            session->tick(frame(1.0 / 60.0), walking(1.f, 0.f));
        REQUIRE(session->interactions().isRunning());
        CHECK(session->sceneId() == kStart);

        for (int i = 0; i < 30; ++i) // the script ends; the player stays inside
            session->tick(frame(1.0 / 60.0), ActorIntentComponent{});
        CHECK_FALSE(session->interactions().isRunning());
        CHECK(session->inventory().count(session->player(), "potion") == 1);
        CHECK(session->sceneId() == kStart);

        for (int i = 0; i < 30; ++i) // out to the left
            session->tick(frame(1.0 / 60.0), walking(-1.f, 0.f));
        CHECK(session->sceneId() == kStart);
        const int ticks =
            tickUntil(*session, f.events, walking(1.f, 0.f), [&] { return session->sceneId() == kSecond; }, 60);
        CHECK(ticks < 60);
    }

    TEST_CASE("walking into a touch interactable starts its script once")
    {
        Fixture f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();
        const EntityID sign = spawnRightOfPlayer(*session, 64.f, 32.f);
        registry.add<InteractableComponent>(sign, "giftPotion", InteractableComponent::Trigger::Touch).targetKey =
            "start/touch_sign";

        std::vector<InteractionRequested> requests;
        Subscription sub =
            f.events.subscribe<InteractionRequested>([&](const InteractionRequested &e) { requests.push_back(e); });
        const int ticks = tickUntil(*session, f.events, walking(1.f, 0.f), [&] { return !requests.empty(); });
        CHECK(ticks < 120);
        REQUIRE(requests.size() == 1);
        REQUIRE(requests[0].candidates.size() == 1);
        CHECK(requests[0].candidates[0].target == sign);
        CHECK(requests[0].candidates[0].targetKey == "start/touch_sign");
        CHECK(session->inventory().count(session->player(), "potion") == 1);

        for (int i = 0; i < 5; ++i) // still inside
            session->tick(frame(1.0 / 60.0), ActorIntentComponent{});
        f.events.dispatch();
        CHECK(requests.size() == 1);
    }

    TEST_CASE("coming near a proximity interactable starts its script once per entry, and not while a script runs")
    {
        Fixture f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();
        const EntityID player = session->player();
        const EntityID creature = spawnRightOfPlayer(*session, 5.f * TestSession::kTileSize, 32.f);
        registry.get<CollisionComponent>(creature)->solid = true; // a proximity zone may be around a solid box
        InteractableComponent &interactable = registry.add<InteractableComponent>(creature);
        interactable.options.push_back({"repeatableGift", "", InteractableComponent::Trigger::Proximity, {},
                                        static_cast<float>(TestSession::kTileSize)});

        // Puts the player `gap` px left of the creature's box, feet level with it.
        const auto placeLeftOf = [&](float gap)
        {
            const AABB box = *Boxes::boxOf(registry, creature);
            const AABB own = *Boxes::boxOf(registry, player);
            auto *pos = registry.get<PositionComponent>(player);
            pos->x += box.x - gap - (own.x + own.width);
            pos->y += box.y + box.height - (own.y + own.height);
        };
        const auto step = [&]
        {
            session->tick(frame(1.0 / 60.0), ActorIntentComponent{});
            f.events.dispatch();
        };
        const auto potions = [&] { return session->inventory().count(player, "potion"); };

        step(); // outside: armed
        placeLeftOf(32.f); // within the one-tile radius
        step();
        CHECK(potions() == 1);
        for (int i = 0; i < 3; ++i) // still inside
            step();
        CHECK(potions() == 1);

        // A script runs: an entry now is dropped, and staying inside doesn't start it later.
        f.events.publish(InteractionRequested::one(player, player, "dialogueThenGift"));
        f.events.dispatch();
        REQUIRE(session->interactions().isRunning());
        placeLeftOf(300.f);
        step();
        placeLeftOf(32.f);
        step();
        CHECK(potions() == 1);
        REQUIRE(f.presenter.finishDialogue()); // dialogueThenGift grants one
        REQUIRE(f.presenter.finishDialogue());
        CHECK_FALSE(session->interactions().isRunning());
        step();
        CHECK(potions() == 2); // only the dialogue's gift: the dropped entry doesn't start later

        placeLeftOf(300.f); // leave and come back: it starts again
        step();
        placeLeftOf(32.f);
        step();
        CHECK(potions() == 3);
    }

    TEST_CASE("a battle script runs to the end of its won list when the opponent's HP hits 0")
    {
        Fixture f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();
        const EntityID wild = spawnOpponent(*session);

        pressInteract(*session, f.events);
        REQUIRE(session->battles().isRunning());
        CHECK(session->interactions().isRunning());
        CHECK(registry.has<CombatantComponent>(session->player()));
        CHECK(registry.has<CombatantComponent>(wild));
        for (int i = 0; i < 10; ++i)
            session->tick(frame(1.0 / 60.0), ActorIntentComponent{});
        CHECK(session->battles().isRunning());

        registry.get<HealthComponent>(wild)->currentHP = 0; // B08 brings damage
        session->tick(frame(1.0 / 60.0), ActorIntentComponent{});
        CHECK_FALSE(session->battles().isRunning());
        CHECK_FALSE(registry.alive(wild)); // a wild loser is removed
        CHECK_FALSE(registry.has<CombatantComponent>(session->player()));
        REQUIRE(f.presenter.dialogues == std::vector<std::string>{"You won!"});
        REQUIRE(f.presenter.finishDialogue());
        CHECK(session->inventory().count(session->player(), "potion") == 1);
        CHECK_FALSE(session->interactions().isRunning());
        CHECK(session->interactionFlags().completed("start/wild", "battleThenGift"));

        const auto ended = f.drain<BattleEnded>();
        REQUIRE(ended.size() == 1);
        CHECK(ended[0].outcome == BattleOutcome::Won);
        for (int i = 0; i < 3; ++i) // the opponent left the spatial index with the registry
            session->tick(frame(1.0 / 60.0), ActorIntentComponent{});
    }

    TEST_CASE("a win's dialogue opens when the battle's Ending is over, and until then nobody walks (D177, D186)")
    {
        Fixture f;
        f.config.battle.ending = 1.5f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();
        const EntityID wild = spawnOpponent(*session);
        draw(registry, wild);
        pressInteract(*session, f.events);
        REQUIRE(session->battles().isRunning());

        int ended = 0;
        const Subscription sub = f.events.subscribe<BattleEnded>([&ended](const BattleEnded &) { ++ended; });
        registry.get<HealthComponent>(wild)->currentHP = 0;
        session->tick(frame(1.0 / 60.0), ActorIntentComponent{});
        f.events.dispatch();
        CHECK(ended == 0);
        CHECK(session->battles().phase() == BattlePhase::Ending);
        CHECK_FALSE(registry.alive(wild));
        REQUIRE(registry.collect<FaintComponent>().size() == 1);
        CHECK(f.presenter.dialogues.empty());
        CHECK(session->interactions().isRunning()); // so no other script, and no evolution, begins

        SUBCASE("the player stands meanwhile, whatever is pressed, and walks after it")
        {
            const float x = playerX(*session);
            const int ticks = tickUntil(*session, f.events, walking(1.f, 0.f), [&] { return !f.presenter.dialogues.empty(); });
            CHECK(ticks >= 89); // 1.5 s, the sum of 1/60 s may fall a step short or long
            CHECK(ticks <= 91);
            CHECK(f.presenter.dialogues == std::vector<std::string>{"You won!"});
            CHECK(ended == 1);
            CHECK_FALSE(session->battles().isRunning());
            CHECK(registry.collect<FaintComponent>().empty());
            CHECK(playerX(*session) == x);
            session->tick(frame(1.0 / 60.0), walking(1.f, 0.f));
            CHECK(playerX(*session) > x);
        }
        SUBCASE("a map change takes both away")
        {
            session->requestMapChange(kSecond);
            session->tick(frame(1.0 / 60.0), ActorIntentComponent{});
            f.events.dispatch();
            CHECK(registry.collect<FaintComponent>().empty());
            CHECK_FALSE(session->battles().isRunning());
            tickUntil(*session, f.events, ActorIntentComponent{}, [] { return false; });
            CHECK(f.presenter.dialogues.empty());
        }
    }

    TEST_CASE("a loss waits for one that just fainted too: no dialogue opens while an effect is seen (D186)")
    {
        Fixture f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();
        const EntityID wild = spawnOpponent(*session);
        draw(registry, wild);
        spawnFlock(*session, wild, 2);
        pressInteract(*session, f.events);
        registry.get<HealthComponent>(wild)->currentHP = 0;
        session->tick(frame(1.0 / 60.0), ActorIntentComponent{});
        REQUIRE(session->battles().isRunning());
        registry.get<HealthComponent>(session->player())->currentHP = 0;
        session->tick(frame(1.0 / 60.0), ActorIntentComponent{});
        REQUIRE(session->battles().phase() == BattlePhase::Ending);
        REQUIRE(registry.collect<FaintComponent>().size() == 1);
        CHECK(f.presenter.dialogues.empty());

        const int ticks = tickUntil(*session, f.events, ActorIntentComponent{}, [&] { return !f.presenter.dialogues.empty(); });
        CHECK(ticks < 60); // 0.92 s from the faint
        CHECK(f.presenter.dialogues == std::vector<std::string>{"You lost..."});
        CHECK(registry.collect<FaintComponent>().empty());
        CHECK_FALSE(session->battles().isRunning());
    }

    TEST_CASE("a member's script starts the battle with its whole swarm, won when all have fainted (D128)")
    {
        Fixture f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();
        const EntityID wild = spawnOpponent(*session);
        const std::vector<EntityID> birds = spawnFlock(*session, wild, 3);

        pressInteract(*session, f.events);
        REQUIRE(session->battles().isRunning());
        const auto opponents = session->battles().opponents();
        REQUIRE(opponents.size() == 4);
        // The starter, the others by distance, the leader last though it is nearer.
        CHECK(opponents[0].id == birds[0]);
        CHECK(opponents[1].id == birds[2]);
        CHECK(opponents[2].id == birds[3]);
        CHECK(opponents[3].id == birds[1]);
        CHECK(opponents[2].fighting);
        CHECK_FALSE(opponents[3].fighting);
        CHECK(registry.has<ReserveComponent>(birds[1]));

        registry.get<HealthComponent>(wild)->currentHP = 0; // the starter; its script goes on
        session->tick(frame(1.0 / 60.0), ActorIntentComponent{});
        CHECK_FALSE(registry.alive(wild));
        REQUIRE(session->battles().isRunning());
        CHECK(registry.has<CombatantComponent>(birds[1]));
        CHECK(f.presenter.dialogues.empty());

        for (std::size_t i = 1; i < birds.size(); ++i)
            registry.get<HealthComponent>(birds[i])->currentHP = 0;
        session->tick(frame(1.0 / 60.0), ActorIntentComponent{});
        CHECK_FALSE(session->battles().isRunning());
        CHECK(f.presenter.dialogues == std::vector<std::string>{"You won!"});
    }

    TEST_CASE("a member of a swarm without a battle fights alone")
    {
        Fixture f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();
        const EntityID wild = spawnOpponent(*session);
        const std::vector<EntityID> birds = spawnFlock(*session, wild, std::nullopt);

        pressInteract(*session, f.events);
        REQUIRE(session->battles().isRunning());
        REQUIRE(session->battles().opponents().size() == 1);
        CHECK(session->battles().opponents()[0].id == wild);
        for (std::size_t i = 1; i < birds.size(); ++i)
        {
            CHECK_FALSE(registry.has<CombatantComponent>(birds[i]));
            CHECK_FALSE(registry.has<ReserveComponent>(birds[i]));
        }
    }

    TEST_CASE("the opponent stops wandering while the battle runs, and the player walks freely")
    {
        Fixture f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();
        const EntityID wild = spawnOpponent(*session);
        pressInteract(*session, f.events); // it may take its first wander step in this tick
        REQUIRE(session->battles().isRunning());
        const PositionComponent start = *registry.get<PositionComponent>(wild);

        const float playerStart = playerX(*session);
        for (int i = 0; i < 60; ++i) // a second walking right: 2 tiles, within the flee distance
            session->tick(frame(1.0 / 60.0), walking(1.f, 0.f));
        CHECK(registry.get<PositionComponent>(wild)->x == start.x);
        CHECK(registry.get<PositionComponent>(wild)->y == start.y);
        CHECK(registry.get<VelocityComponent>(wild)->vx == 0.f);
        CHECK(playerX(*session) > playerStart);
        CHECK(session->battles().isRunning());
    }

    TEST_CASE("walking more than 6 tiles from the opponent flees: the fled list (empty), then the script goes on")
    {
        Fixture f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();
        const EntityID wild = spawnOpponent(*session);
        pressInteract(*session, f.events);
        REQUIRE(session->battles().isRunning());

        const int ticks =
            tickUntil(*session, f.events, walking(-1.f, 0.f), [&] { return !session->battles().isRunning(); }, 240);
        CHECK(ticks < 240);
        CHECK(registry.alive(wild)); // fled from: it stays
        CHECK(f.presenter.dialogues.empty());
        CHECK(session->inventory().count(session->player(), "potion") == 1);
        CHECK_FALSE(session->interactions().isRunning());
    }

    TEST_CASE("a warp entered during a battle is ignored: the battle runs inside its script")
    {
        Fixture f;
        auto session = f.makeSession();
        spawnOpponent(*session);
        Registry &registry = session->world().registry();
        const EntityID warp = spawnRightOfPlayer(*session, 40.f, 32.f);
        registry.add<WarpComponent>(warp, kSecond, "default");
        session->tick(frame(1.0 / 60.0), ActorIntentComponent{}); // the warp sees the player outside: armed
        pressInteract(*session, f.events);
        REQUIRE(session->battles().isRunning());

        for (int i = 0; i < 15; ++i) // 32 px right, into the warp
            session->tick(frame(1.0 / 60.0), walking(1.f, 0.f));
        f.events.dispatch();
        CHECK(session->sceneId() == kStart);
        CHECK(session->battles().isRunning());
    }

    TEST_CASE("popUp shows text half a tile above its owner, which rises and fades on once the owner is gone")
    {
        Fixture f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();
        const EntityID owner = spawnRightOfPlayer(*session, 100.f, 16.f);
        const PositionComponent at = *registry.get<PositionComponent>(owner);

        session->popUp(owner, {at.x, at.y}, "-12", Color::White);
        const auto popups = registry.collect<TextRenderComponent>();
        REQUIRE(popups.size() == 1);
        CHECK(registry.get<TextRenderComponent>(popups[0])->text == "-12");
        CHECK(registry.get<PositionComponent>(popups[0])->x == at.x);
        CHECK(registry.get<PositionComponent>(popups[0])->y == at.y - f.config.tileSize * 0.5f);

        registry.destroy(owner); // a fainted wild creature
        for (int i = 0; i < 30; ++i)
            session->tick(frame(1.0 / 60.0), ActorIntentComponent{});
        REQUIRE(registry.alive(popups[0]));
        CHECK(registry.get<PositionComponent>(popups[0])->x == at.x);
        CHECK(registry.get<PositionComponent>(popups[0])->y < at.y - f.config.tileSize * 0.5f);
        CHECK(registry.get<TextRenderComponent>(popups[0])->color.a < 255);
    }

    TEST_CASE("popUp is centred with a shadow, and takes a size, an edge and how high its top is (EI04)")
    {
        Fixture f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();
        const float y = 100.f - f.config.tileSize * 0.5f;

        session->popUp(session->player(), {50.f, 100.f}, "+5 Exp", Color::White);
        session->popUp(session->player(), {50.f, 100.f}, "-24", Color::White, {22, TextEdge::Border}, 70.f);
        const auto popups = registry.collect<TextRenderComponent>();
        REQUIRE(popups.size() == 2);
        const TextRenderComponent &plain = *registry.get<TextRenderComponent>(popups[0]);
        CHECK(plain.centred);
        CHECK(plain.characterSize == FloatingTextSystem::kPopupCharacterSize);
        CHECK(plain.edge == TextEdge::Shadow);
        CHECK(plain.stretchX == FloatingTextSystem::kPopupStretch);
        CHECK(registry.get<PositionComponent>(popups[0])->y == y);
        const TextRenderComponent &styled = *registry.get<TextRenderComponent>(popups[1]);
        CHECK(styled.centred);
        CHECK(styled.characterSize == 22);
        CHECK(styled.edge == TextEdge::Border);
        CHECK(styled.stretchX == FloatingTextSystem::kPopupStretch);
        CHECK(registry.get<PositionComponent>(popups[1])->y == 30.f);
    }

    TEST_CASE("tickUnderOverlay ends what a battle left without a tick, moves nobody, and does nothing while one runs")
    {
        Fixture f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();
        const auto leaveEffects = [&]
        {
            const EntityID wave = registry.create();
            registry.add<PositionComponent>(wave, 10.f, 10.f);
            registry.add<WaveComponent>(wave); // its attacker is nobody
            const EntityID projectile = registry.create();
            registry.add<PositionComponent>(projectile, 10.f, 10.f);
            registry.add<ProjectileComponent>(projectile);
            const EntityID shot = registry.create();
            registry.add<OneShotComponent>(shot);
            registry.add<LifetimeComponent>(shot).remainingSeconds = 0.5f;
            session->popUp(session->player(), {100.f, 100.f}, "-12", engine::Color{255, 255, 255, 255});
            const EntityID burst = registry.create();
            registry.add<BurstComponent>(burst);
            const EntityID cone = registry.create();
            registry.add<PositionComponent>(cone, 10.f, 10.f);
            registry.add<ConeComponent>(cone);
            return std::vector<EntityID>{wave, shot, registry.collect<TextRenderComponent>().at(0), projectile, burst,
                                         cone};
        };
        const float x = playerX(*session);
        const std::vector<EntityID> left = leaveEffects();
        session->tickUnderOverlay(frame(0.3, 18));
        CHECK_FALSE(registry.alive(left[0]));
        CHECK(registry.collect<WaveEndComponent>().empty());
        CHECK_FALSE(registry.alive(left[3]));
        CHECK(registry.collect<ProjectileEndComponent>().empty());
        CHECK_FALSE(registry.alive(left[4]));
        CHECK_FALSE(registry.alive(left[5]));
        CHECK(registry.alive(left[1]));
        session->tickUnderOverlay(frame(0.3, 18));
        CHECK_FALSE(registry.alive(left[1]));
        REQUIRE(registry.alive(left[2]));
        CHECK(registry.get<TextRenderComponent>(left[2])->color.a == doctest::Approx(127).epsilon(0.02)); // 0.6 of its 1.2 s: half faded
        session->tickUnderOverlay(frame(0.7, 42));
        CHECK_FALSE(registry.alive(left[2]));
        CHECK(playerX(*session) == x);

        spawnOpponent(*session);
        pressInteract(*session, f.events);
        REQUIRE(session->battles().isRunning());
        const std::vector<EntityID> held = leaveEffects();
        session->tickUnderOverlay(frame(2.0, 120));
        for (const EntityID id : held)
            CHECK(registry.alive(id));
    }

    TEST_CASE("under an overlay lifetimes run by the fixed steps, and a frame without one ages nothing (D198)")
    {
        Fixture f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();
        const EntityID shot = registry.create();
        registry.add<OneShotComponent>(shot);
        registry.add<LifetimeComponent>(shot).remainingSeconds = 0.5f;

        session->tickUnderOverlay(frame(0.25, 0));
        CHECK(registry.get<LifetimeComponent>(shot)->remainingSeconds == 0.5f);
        session->tickUnderOverlay(frame(0.25, 15));
        CHECK(registry.get<LifetimeComponent>(shot)->remainingSeconds == doctest::Approx(0.25f));
    }

    TEST_CASE("under an overlay held keys move nobody, and a press and a map change wait for the next tick (D198)")
    {
        Fixture f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();
        const EntityID sign = spawnAtPlayer(*session);
        registry.add<InteractableComponent>(sign, "unknown");
        registry.add<CollisionComponent>(sign, -8.f, -16.f, 16.f, 16.f, false);
        const float x = playerX(*session);
        ActorIntentComponent input = walking(1.f, 0.f);
        input.interact = true;

        session->steer(input);
        session->requestMapChange(kSecond);
        session->tickUnderOverlay(frame(0.5, 30));
        CHECK(playerX(*session) == x);
        CHECK(f.drain<InteractionRequested>().empty());
        CHECK(session->playerInput().pending().interact);
        CHECK(session->mapChangePending());
        CHECK(session->sceneId() == kStart);

        session->tick(frame(1.0 / 60.0)); // everything runs again: the press is used, then the map changes
        CHECK(f.drain<InteractionRequested>().size() == 1);
        CHECK_FALSE(session->mapChangePending());
        CHECK(session->sceneId() == kSecond);
        const float arrived = playerX(*session);
        session->tick(frame(1.0 / 60.0)); // what was held is held still
        CHECK(playerX(*session) > arrived);
    }

    TEST_CASE("teachPlayer gives the player the moves that exist, and changes nothing if none does")
    {
        Fixture f;
        auto session = f.makeSession();
        auto &moveset = session->world().registry().add<MovesetComponent>(session->player());
        session->teachPlayer(std::vector<std::string_view>{"no_such_move"});
        CHECK(moveset.count == 0);
        session->teachPlayer(std::vector<std::string_view>{"no_such_move", "tackle"});
        REQUIRE(moveset.count == 1);
        CHECK(moveset.slots[0].valid());
    }

    TEST_CASE("an attack press in a battle dashes the player at its aim in the next fixed step, and the opponent loses HP")
    {
        Fixture f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();
        const EntityID wild = spawnOpponent(*session);
        pressInteract(*session, f.events);
        REQUIRE(session->battles().isRunning());
        armForBattle(*session, f.loaded.assets, wild);
        registry.get<PositionComponent>(wild)->x += 96.f; // 1.5 tiles right, in Tackle's range (3)
        const PositionComponent origin = *registry.get<PositionComponent>(session->player());
        const Vec2f from = boxCentre(registry, session->player());
        const Vec2f target = boxCentre(registry, wild);
        int damaged = 0;
        Subscription sub = f.events.subscribe<CombatantDamaged>([&](const CombatantDamaged &) { ++damaged; });

        // Pressed in a frame without a fixed step; the next frame's input has no
        // press and another aim, and the press keeps its own.
        session->tick(frame(1.0 / 60.0, 0), attacking(0, target)); // the opponent's box centre
        CHECK_FALSE(dashing(registry, session->player()));
        session->tick(frame(1.0 / 60.0), ActorIntentComponent{});
        const auto *dash = ActorAction::motion<DashState>(registry.get<ActionComponent>(session->player()));
        REQUIRE(dash != nullptr);
        const Vec2f toTarget{target.x - from.x, target.y - from.y};
        const float length = std::sqrt(toTarget.x * toTarget.x + toTarget.y * toTarget.y);
        CHECK(dash->dir.x == doctest::Approx(toTarget.x / length));
        CHECK(dash->dir.y == doctest::Approx(toTarget.y / length));
        CHECK(dash->dir.x > 0.9f); // mostly right: the opponent is 96 px right, at about the same height

        for (int i = 0; i < 120 && dashing(registry, session->player()); ++i)
        {
            session->tick(frame(1.0 / 60.0), ActorIntentComponent{});
            f.events.dispatch();
        }
        CHECK_FALSE(dashing(registry, session->player()));
        CHECK(registry.get<PositionComponent>(session->player())->x == origin.x);
        CHECK(registry.get<PositionComponent>(session->player())->y == origin.y);
        CHECK(registry.get<HealthComponent>(wild)->currentHP < 19);
        CHECK(damaged == 1);
        CHECK(session->battles().isRunning());
    }

    TEST_CASE("a dash goes through a wandering Pokemon to the opponent behind it (D181)")
    {
        Fixture f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();
        const EntityID wild = spawnOpponent(*session);
        pressInteract(*session, f.events);
        REQUIRE(session->battles().isRunning());
        armForBattle(*session, f.loaded.assets, wild);
        registry.get<PositionComponent>(wild)->x += 150.f; // in Tackle's range (3 tiles)
        const EntityID bystander = spawnBystander(*session, 70.f);
        const float origin = playerX(*session);

        session->tick(frame(1.0 / 60.0), attacking(0, boxCentre(registry, wild)));
        REQUIRE(dashing(registry, session->player()));
        for (int i = 0; i < 120 && dashing(registry, session->player()); ++i)
            session->tick(frame(1.0 / 60.0), ActorIntentComponent{});
        CHECK(playerX(*session) == origin);
        CHECK(registry.get<HealthComponent>(wild)->currentHP < 19);
        CHECK_FALSE(registry.has<CombatantComponent>(bystander));
    }

    TEST_CASE("a wanderer walks out of the battle's circle, through an opponent in its way (D181)")
    {
        Fixture f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();
        const EntityID wild = spawnOpponent(*session);
        pressInteract(*session, f.events);
        REQUIRE(session->battles().isRunning());
        registry.get<PositionComponent>(wild)->x += 100.f;
        registry.get<CollisionComponent>(wild)->solid = true;
        const EntityID bystander = spawnBystander(*session, 60.f);
        const float radius = session->battles().area()->radius();

        for (int i = 0; i < 180; ++i)
            session->tick(frame(1.0 / 60.0), ActorIntentComponent{});
        REQUIRE(session->battles().isRunning());
        const float out = registry.get<PositionComponent>(bystander)->x - playerX(*session);
        CHECK(out > radius);
        CHECK(out < radius + 2.f); // it stands at the edge
    }

    TEST_CASE("after a battle that ends with the player in a wanderer both can walk away (D181)")
    {
        Fixture f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();
        const EntityID wild = spawnOpponent(*session);
        registry.add<ElevationComponent>(session->player());
        pressInteract(*session, f.events);
        REQUIRE(session->battles().isRunning());
        const EntityID bystander = spawnBystander(*session, 4.f);
        registry.get<HealthComponent>(wild)->currentHP = 0;
        session->tick(frame(1.0 / 60.0), ActorIntentComponent{});
        REQUIRE_FALSE(session->battles().isRunning());

        const float player = playerX(*session);
        const float other = registry.get<PositionComponent>(bystander)->x;
        REQUIRE(other - player < 16.f); // the boxes overlap
        auto &ai = *registry.get<WanderAIComponent>(bystander);
        ai.state = CreatureState::Moving;
        ai.targetX = other + 100.f;
        ai.targetY = registry.get<PositionComponent>(bystander)->y;
        session->tick(frame(1.0 / 60.0), walking(-1.f, 0.f));
        CHECK(playerX(*session) < player);
        CHECK(registry.get<PositionComponent>(bystander)->x > other);
    }

    TEST_CASE("in a battle only what was dropped is picked up - what lies on the map is, once it is over (D185)")
    {
        Fixture f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();
        const EntityID wild = spawnOpponent(*session);
        pressInteract(*session, f.events);
        REQUIRE(session->battles().isRunning());
        const EntityID lying = spawnAtPlayer(*session);
        const EntityID dropped = spawnAtPlayer(*session);
        registry.add<WorldItemComponent>(lying, "potion", 2);
        registry.add<WorldItemComponent>(dropped, "potion", 3);
        registry.add<DroppedComponent>(dropped);
        for (EntityID id : {lying, dropped})
            registry.add<CollisionComponent>(id, -8.f, -16.f, 16.f, 16.f, false);
        const auto potions = [&] { return session->inventory().count(session->player(), "potion"); };

        for (int i = 0; i < 5; ++i)
            session->tick(frame(1.0 / 60.0), ActorIntentComponent{});
        CHECK(potions() == 3);
        CHECK_FALSE(registry.alive(dropped));
        CHECK(registry.alive(lying));

        registry.get<HealthComponent>(wild)->currentHP = 0;
        session->tick(frame(1.0 / 60.0), ActorIntentComponent{});
        REQUIRE_FALSE(session->battles().isRunning());
        CHECK(potions() == 5);
        CHECK_FALSE(registry.alive(lying));
    }

    TEST_CASE("a dropped item goes on bouncing under an overlay, in its place, and is picked up after it (D195)")
    {
        Fixture f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();
        const EntityID item = spawnAtPlayer(*session);
        registry.add<WorldItemComponent>(item, "potion", 1);
        registry.add<CollisionComponent>(item, -8.f, -16.f, 16.f, 16.f, false);
        registry.add<DroppedComponent>(item);
        registry.add<DropBounceComponent>(item);
        const float y = registry.get<PositionComponent>(item)->y;

        session->tick(frame(0.1, 6), ActorIntentComponent{});
        REQUIRE(registry.alive(item)); // the player stands on it, but it hasn't landed
        session->tickUnderOverlay(frame(0.1, 6));
        CHECK(registry.get<DropBounceComponent>(item)->z == doctest::Approx(0.4f * f.config.tileSize).epsilon(0.001));
        CHECK(registry.get<PositionComponent>(item)->y == y);
        session->tickUnderOverlay(frame(0.7, 42));
        REQUIRE(registry.alive(item));
        CHECK_FALSE(registry.has<DropBounceComponent>(item));
        CHECK(session->inventory().count(session->player(), "potion") == 0);

        session->tick(frame(1.0 / 60.0), ActorIntentComponent{});
        CHECK_FALSE(registry.alive(item));
        CHECK(session->inventory().count(session->player(), "potion") == 1);
    }

    TEST_CASE("a proximity zone entered in a battle doesn't start its script when the battle ends")
    {
        Fixture f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();
        const EntityID ambush = spawnRightOfPlayer(*session, 5.f * TestSession::kTileSize, 32.f);
        registry.add<InteractableComponent>(ambush).options.push_back(
            {"repeatableGift", "", InteractableComponent::Trigger::Proximity, {},
             static_cast<float>(TestSession::kTileSize)});
        const auto tick = [&](int ticks)
        {
            for (int i = 0; i < ticks; ++i)
            {
                session->tick(frame(1.0 / 60.0), ActorIntentComponent{});
                f.events.dispatch();
            }
        };
        const auto potions = [&] { return session->inventory().count(session->player(), "potion"); };
        const auto putPlayer = [&](float dx) // from the ambush
        { registry.get<PositionComponent>(session->player())->x = registry.get<PositionComponent>(ambush)->x + dx; };

        tick(1); // outside: armed
        const EntityID wild = spawnOpponent(*session);
        pressInteract(*session, f.events);
        REQUIRE(session->battles().isRunning());
        putPlayer(-60.f); // inside, and not too far from the opponent
        tick(2);
        REQUIRE(session->battles().isRunning());
        registry.get<HealthComponent>(wild)->currentHP = 0;
        tick(1);
        REQUIRE_FALSE(session->battles().isRunning());
        REQUIRE(f.presenter.finishDialogue()); // "You won!", then the script's potion
        REQUIRE_FALSE(session->interactions().isRunning());
        tick(3);
        CHECK(potions() == 1);

        putPlayer(-300.f); // out and in again: now it starts
        tick(1);
        putPlayer(-60.f);
        tick(1);
        CHECK(potions() == 2);
    }

    TEST_CASE("an armed opponent walks up and tackles on its cooldown until the battle is Lost, the player never attacking")
    {
        Fixture f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();
        const EntityID wild = spawnOpponent(*session);
        armForBattle(*session, f.loaded.assets, wild);
        MovesetComponent &moves = registry.add<MovesetComponent>(wild); // before the start, which reads its reach
        moves.slots[0] = f.loaded.assets.handle<MoveMetadata>("tackle"); // the fixture's: 3 tiles
        moves.count = 1;
        pressInteract(*session, f.events);
        REQUIRE(session->battles().isRunning());
        const EntityID player = session->player();
        registry.get<PositionComponent>(wild)->x += 5 * f.config.tileSize; // out of reach, within the flee distance
        registry.get<HealthComponent>(player)->currentHP = 6;
        const float startX = registry.get<PositionComponent>(wild)->x;
        int hitsOnPlayer = 0;
        Subscription sub = f.events.subscribe<CombatantDamaged>([&](const CombatantDamaged &e)
        {
            if (e.target == player)
                ++hitsOnPlayer;
        });

        // Walking up: a second at 60 px/s closes it from 304 px to about 244 px, still out of reach (173 px).
        for (int i = 0; i < 60; ++i)
            session->tick(frame(1.0 / 60.0), ActorIntentComponent{});
        f.events.dispatch();
        CHECK(registry.get<PositionComponent>(wild)->x < startX - 50.f);
        CHECK(hitsOnPlayer == 0);

        const int ticks = tickUntil(*session, f.events, ActorIntentComponent{},
                                    [&] { return !session->battles().isRunning(); }, 60 * 30);
        CHECK(ticks < 60 * 30);
        CHECK(hitsOnPlayer >= 1);
        REQUIRE(f.presenter.dialogues == std::vector<std::string>{"You lost..."});
        CHECK(registry.get<HealthComponent>(player)->currentHP == registry.get<HealthComponent>(player)->maxHP);
        CHECK(registry.alive(wild)); // a loss leaves the opponent
        CHECK_FALSE(registry.has<BattleAIComponent>(wild));
        CHECK(registry.get<HealthComponent>(wild)->currentHP == 19); // the player never attacked
    }

    TEST_CASE("an exchange: the opponent's Tackle hurts the player, who stands for the hurt time, then walks and attacks (M05b)")
    {
        Fixture f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();
        const EntityID wild = spawnOpponent(*session);
        armForBattle(*session, f.loaded.assets, wild);
        MovesetComponent &moves = registry.add<MovesetComponent>(wild); // before the start, which reads its reach
        moves.slots[0] = f.loaded.assets.handle<MoveMetadata>("tackle");
        moves.count = 1;
        pressInteract(*session, f.events);
        REQUIRE(session->battles().isRunning());
        const EntityID player = session->player();
        registry.get<PositionComponent>(wild)->x += 5 * f.config.tileSize;
        auto hurt = [&] { return ActorAction::isHurt(registry.get<ActionComponent>(player)); };

        // The opponent walks up and tackles; the player stands.
        CHECK(tickUntil(*session, f.events, ActorIntentComponent{}, hurt, 60 * 10) < 60 * 10);
        REQUIRE(session->battles().isRunning());

        // Hurt (0.2 s, 12 steps): walking does nothing for a while...
        const float x = playerX(*session);
        for (int i = 0; i < 5; ++i)
            session->tick(frame(1.0 / 60.0), walking(-1.f, 0.f));
        CHECK(hurt());
        CHECK(playerX(*session) == x);
        // ...then it ends, and the player walks away.
        CHECK(tickUntil(*session, f.events, walking(-1.f, 0.f), [&] { return !hurt(); }) <= 8);
        for (int i = 0; i < 10; ++i)
            session->tick(frame(1.0 / 60.0), walking(-1.f, 0.f));
        CHECK(playerX(*session) < x);

        // And attacks: a fresh press starts its Tackle in the next fixed step.
        session->tick(frame(1.0 / 60.0), attacking(0, boxCentre(registry, wild)));
        CHECK(dashing(registry, player));
    }

    TEST_CASE("an attack press outside a battle, or on an empty slot, does nothing")
    {
        Fixture f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();
        const EntityID wild = spawnOpponent(*session);
        armForBattle(*session, f.loaded.assets, wild);
        const Vec2f centre = boxCentre(registry, session->player());
        const Vec2f right{centre.x + 96.f, centre.y};

        session->tick(frame(1.0 / 60.0), attacking(0, right)); // no battle yet
        CHECK_FALSE(dashing(registry, session->player()));
        CHECK_FALSE(registry.has<CombatantComponent>(session->player()));

        pressInteract(*session, f.events);
        REQUIRE(session->battles().isRunning());
        for (std::size_t slot : {std::size_t{1}, std::size_t{2}, std::size_t{3}})
        {
            CAPTURE(slot);
            session->tick(frame(1.0 / 60.0), attacking(slot, right));
            CHECK_FALSE(dashing(registry, session->player()));
            CHECK(registry.get<CombatantComponent>(session->player())->cooldowns[0] == 0.f);
        }
        CHECK(registry.get<HealthComponent>(wild)->currentHP == 19);
    }

    TEST_CASE("an attack press not yet used when the map changes is dropped")
    {
        Fixture f;
        auto session = f.makeSession();
        session->requestMapChange(kSecond);
        // No fixed step: the press waits, then the map changes at the end of the tick.
        session->tick(frame(1.0 / 60.0, 0), attacking(0, {10000.f, 0.f}));
        f.events.dispatch();
        REQUIRE(session->sceneId() == kSecond);

        Registry &registry = session->world().registry();
        const EntityID wild = spawnOpponent(*session);
        armForBattle(*session, f.loaded.assets, wild);
        pressInteract(*session, f.events); // the opponent's battle script
        REQUIRE(session->battles().isRunning());
        session->tick(frame(1.0 / 60.0), ActorIntentComponent{});
        CHECK_FALSE(dashing(registry, session->player()));
    }

    TEST_CASE("a map change aborts the battle and its script, and the session runs on")
    {
        Fixture f;
        auto session = f.makeSession();
        spawnOpponent(*session);
        pressInteract(*session, f.events);
        REQUIRE(session->battles().isRunning());

        session->requestMapChange(kSecond);
        session->tick(frame(1.0 / 60.0), ActorIntentComponent{});
        f.events.dispatch(); // MapLoaded
        CHECK_FALSE(session->battles().isRunning());
        CHECK_FALSE(session->interactions().isRunning());
        session->tick(frame(1.0 / 60.0), ActorIntentComponent{});
        CHECK(f.presenter.dialogues.empty());
        CHECK(session->inventory().count(session->player(), "potion") == 0);
    }
}

} // namespace pokemon_rpg
