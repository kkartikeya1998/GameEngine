// Tests for GameSession (game/session/GameSession.h), built from fixtures:
// session.json (a "grass" tile, a "player" archetype with a collision box)
// plus items.json, and the maps under fixtures/session_maps/ (910: 20x12,
// 911: 10x8 with "spawn" {96, 160}, all grass).
#include <doctest/doctest.h>

#include <memory>
#include <string>
#include <vector>

#include "TestAssets.h"
#include "TestEvents.h"
#include "TestPresenter.h"
#include "engine/ecs/components/CameraComponent.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/time/FrameTime.h"
#include "engine/utility/EngineExceptions.h"
#include "game/core/GameConfig.h"
#include "game/core/Random.h"
#include "game/ecs/interaction/InteractableComponent.h"
#include "game/ecs/interaction/WorldItemComponent.h"
#include "game/ecs/player/PlayerControlComponent.h"
#include "game/ecs/health/HealthComponent.h"
#include "game/session/GameSession.h"

namespace
{
    constexpr int kStartMap = 910;
    constexpr int kSecondMap = 911;
    constexpr SpawnPoint kSpawn{640.f, 384.f}; // map 910's centre at tile size 64

    GameConfig testConfig()
    {
        GameConfig config;
        config.tileSize = 64.f; // map 910 is 1280x768, larger than the 1024x576 camera view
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
        std::unique_ptr<AssetDatabase> assets = TestAssets::makeAssets({"session.json", "items.json"});
        EventBus events;
        GameConfig config = testConfig();
        Random random{1};
        TestPresenter presenter; // outlives the session, as GameplayState's does

        SessionDeps deps()
        {
            return SessionDeps{*assets, events, config, random, presenter,
                               {MapRef{910, TestAssets::fixture("session_maps/start.json")},
                                MapRef{911, TestAssets::fixture("session_maps/second.json")}}};
        }

        std::unique_ptr<GameSession> makeSession(SpawnPoint spawn = kSpawn)
        {
            return std::make_unique<GameSession>(deps(), kStartMap, spawn);
        }

        template <typename E>
        std::vector<E> drain() { return TestEvents::drain<E>(events); }
    };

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
}

TEST_SUITE("GameSession")
{
    TEST_CASE("construction loads the map and spawns the player, and the camera centred on it")
    {
        Fixture f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();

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

    TEST_CASE("an unknown start map throws EngineException from the constructor")
    {
        Fixture f;
        CHECK_THROWS_AS(GameSession(f.deps(), 12345, kSpawn), EngineException);
    }

    TEST_CASE("tick moves the player, and the camera follows in the same tick")
    {
        Fixture f;
        auto session = f.makeSession();
        PlayerControlComponent input;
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

    TEST_CASE("an item under the player is granted during tick and leaves the world")
    {
        Fixture f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();
        EntityID item = spawnAtPlayer(*session);
        registry.add<WorldItemComponent>(item, "potion", 2);
        registry.add<CollisionComponent>(item, -8.f, -16.f, 16.f, 16.f, false);

        session->tick(frame(1.0 / 60.0), PlayerControlComponent{});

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
        registry.add<InteractableComponent>(sign, "giftPotion").targetKey = "910/map_objects/0";
        registry.add<CollisionComponent>(sign, -8.f, -16.f, 16.f, 16.f, false);

        PlayerControlComponent input;
        input.interactRequested = true;
        session->tick(frame(1.0 / 60.0), input);

        const auto requests = f.drain<InteractionRequested>();
        REQUIRE(requests.size() == 1);
        CHECK(requests[0].actor == session->player());
        CHECK(requests[0].target == sign);
        CHECK(requests[0].interactionId == "giftPotion");
        CHECK(requests[0].targetKey == "910/map_objects/0");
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

        session->requestMapChange(kSecondMap, SpawnPoint{100.f, 100.f});
        CHECK(session->mapChangePending());
        CHECK(session->mapId() == kStartMap); // nothing changes until tick
        CHECK(registry.alive(stray));

        std::vector<ItemGranted> granted;
        std::vector<MapLoaded> loaded;
        Subscription grantedSub = f.events.subscribe<ItemGranted>([&](const ItemGranted &e) { granted.push_back(e); });
        Subscription loadedSub = f.events.subscribe<MapLoaded>([&](const MapLoaded &e) { loaded.push_back(e); });
        PlayerControlComponent input;
        input.move = {1.f, 0.f};
        session->tick(frame(1.0 / 60.0), input);
        f.events.dispatch();

        // The systems ran on the old map: the pickup was granted to the old player...
        REQUIRE(granted.size() == 1);
        CHECK(granted[0].owner == oldPlayer);
        // ...then the map was replaced.
        CHECK_FALSE(session->mapChangePending());
        CHECK(session->mapId() == kSecondMap);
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

    TEST_CASE("MapLoaded carries the new map id, player and camera, and the camera follows the new player")
    {
        Fixture f;
        auto session = f.makeSession();
        const EntityID oldPlayer = session->player();
        const EntityID oldCamera = session->camera();

        session->requestMapChange(kSecondMap, SpawnPoint{100.f, 100.f});
        session->tick(frame(1.0 / 60.0), PlayerControlComponent{});
        const auto loaded = f.drain<MapLoaded>();

        REQUIRE(loaded.size() == 1);
        CHECK(loaded[0].mapId == kSecondMap);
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
        PlayerControlComponent input;
        input.move = {1.f, 0.f};
        session->tick(frame(1.0 / 60.0), input);
        CHECK(playerX(*session) > 100.f);
        CHECK(cam->centerX == 320.f); // map 911 (640x512) is smaller than the view: centred on the world
        CHECK(cam->centerY == 256.f);
        CHECK(f.drain<MapLoaded>().empty()); // one change, one event
    }

    TEST_CASE("the spawn is the requested one, else the map's spawn, else the fallback")
    {
        Fixture f;
        auto session = std::make_unique<GameSession>(f.deps(), kStartMap); // map 910 has no "spawn"
        Registry &registry = session->world().registry();
        const auto *pos = registry.get<PositionComponent>(session->player());
        REQUIRE(pos != nullptr);
        CHECK(pos->x == kFallbackSpawn.x);
        CHECK(pos->y == kFallbackSpawn.y);

        session->requestMapChange(kSecondMap); // map 911 has "spawn": {"x": 96, "y": 160}
        session->tick(frame(1.0 / 60.0, 0), PlayerControlComponent{});
        pos = registry.get<PositionComponent>(session->player());
        REQUIRE(pos != nullptr);
        CHECK(pos->x == 96.f);
        CHECK(pos->y == 160.f);

        session->requestMapChange(kSecondMap, SpawnPoint{300.f, 200.f}); // a requested spawn wins
        session->tick(frame(1.0 / 60.0, 0), PlayerControlComponent{});
        pos = registry.get<PositionComponent>(session->player());
        REQUIRE(pos != nullptr);
        CHECK(pos->x == 300.f);
        CHECK(pos->y == 200.f);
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

        session->requestMapChange(kSecondMap);
        session->tick(frame(1.0 / 60.0), PlayerControlComponent{});

        CHECK(session->inventory().count(session->player(), "potion") == 3);
        health = registry.get<HealthComponent>(session->player());
        REQUIRE(health != nullptr);
        CHECK(health->currentHP == 40);
        CHECK(health->maxHP == maxHP);

        // The service still works against the same registry with the new id.
        CHECK(grant(session->player(), "potion", 1));
        CHECK(session->inventory().count(session->player(), "potion") == 4);
    }

    TEST_CASE("an unconsumed interact press is dropped by a map change")
    {
        Fixture f;
        auto session = f.makeSession();

        PlayerControlComponent press;
        press.interactRequested = true;
        session->requestMapChange(kSecondMap);
        session->tick(frame(1.0 / 120.0, 0), press); // no fixed step: the press is still pending

        Registry &registry = session->world().registry();
        EntityID sign = spawnAtPlayer(*session);
        registry.add<InteractableComponent>(sign, "giftPotion");
        registry.add<CollisionComponent>(sign, -8.f, -16.f, 16.f, 16.f, false);
        session->tick(frame(1.0 / 60.0, 1), PlayerControlComponent{});

        CHECK(f.drain<InteractionRequested>().empty());
    }

    TEST_CASE("the last map change requested before a tick wins")
    {
        Fixture f;
        auto session = f.makeSession();
        session->requestMapChange(kSecondMap);
        session->requestMapChange(kStartMap, kSpawn);
        session->tick(frame(1.0 / 60.0, 0), PlayerControlComponent{});

        const auto loaded = f.drain<MapLoaded>();
        REQUIRE(loaded.size() == 1);
        CHECK(loaded[0].mapId == kStartMap);
        CHECK(session->activeMap().getWidth() == 20);
    }

    TEST_CASE("an unknown map id throws from the tick that applies it, and is not retried")
    {
        Fixture f;
        auto session = f.makeSession();
        session->requestMapChange(12345);
        CHECK_THROWS_AS(session->tick(frame(1.0 / 60.0), PlayerControlComponent{}), EngineException);
        CHECK_FALSE(session->mapChangePending());
    }

    TEST_CASE("an unknown map id throws before the current map and entities are touched")
    {
        Fixture f;
        auto session = f.makeSession();
        const EntityID player = session->player();
        session->requestMapChange(12345);
        CHECK_THROWS_AS(session->tick(frame(1.0 / 60.0), PlayerControlComponent{}), EngineException);
        const GameSession &readOnly = *session; // the const world() renderers use
        CHECK(readOnly.world().registry().alive(player));
        CHECK(session->activeMap().getWidth() == 20);
        CHECK(session->mapId() == kStartMap);
    }

    TEST_CASE("the session's director runs a requested script, and its Wait steps advance with tick")
    {
        Fixture f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();
        EntityID sign = spawnAtPlayer(*session);
        registry.add<InteractableComponent>(sign, "waitThenGift"); // waits 0.5 s, then grants a potion
        registry.add<CollisionComponent>(sign, -8.f, -16.f, 16.f, 16.f, false);

        PlayerControlComponent press;
        press.interactRequested = true;
        session->tick(frame(1.0 / 60.0), press);
        f.events.dispatch(); // OnFrameEnd: the director starts the script
        REQUIRE(session->interactions().isRunning());

        session->tick(frame(0.3, 0), PlayerControlComponent{}); // the Update stage runs without a fixed step
        CHECK(session->inventory().count(session->player(), "potion") == 0);
        session->tick(frame(0.3, 0), PlayerControlComponent{});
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

        PlayerControlComponent press;
        press.interactRequested = true;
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
        PlayerControlComponent press;
        press.interactRequested = true;
        session->tick(frame(1.0 / 60.0), press);
        f.events.dispatch();
        REQUIRE(session->interactions().isRunning());

        session->requestMapChange(kSecondMap);
        session->tick(frame(1.0 / 60.0), PlayerControlComponent{});
        f.events.dispatch(); // MapLoaded
        CHECK_FALSE(session->interactions().isRunning());

        REQUIRE(f.presenter.finishDialogue()); // the open dialogue closes
        CHECK(f.presenter.dialogues.size() == 1);
        CHECK(session->inventory().count(session->player(), "potion") == 0);
    }

    // D6: the gift works once per target, also after leaving the map and
    // coming back (the target is respawned with a new EntityID).
    TEST_CASE("a completed one-shot stays completed after a map change and back")
    {
        Fixture f;
        auto session = f.makeSession();
        auto placeSign = [&]
        {
            Registry &registry = session->world().registry();
            EntityID sign = spawnAtPlayer(*session);
            registry.add<InteractableComponent>(sign, "giftPotion").targetKey = "910/map_objects/0";
            registry.add<CollisionComponent>(sign, -8.f, -16.f, 16.f, 16.f, false);
        };
        auto interact = [&]
        {
            PlayerControlComponent press;
            press.interactRequested = true;
            session->tick(frame(1.0 / 60.0), press);
            f.events.dispatch();
        };
        auto changeMap = [&](int mapId)
        {
            session->requestMapChange(mapId, kSpawn);
            session->tick(frame(1.0 / 60.0), PlayerControlComponent{});
            f.events.dispatch();
        };

        placeSign();
        interact();
        CHECK(session->inventory().count(session->player(), "potion") == 1);
        interact(); // E again on the same target: nothing
        CHECK(session->inventory().count(session->player(), "potion") == 1);

        changeMap(kSecondMap);
        changeMap(kStartMap);
        placeSign(); // as MapSpawner would: a new entity with the same key
        interact();
        CHECK(session->inventory().count(session->player(), "potion") == 1); // carried over, not granted again
        CHECK(session->interactionFlags().completed("910/map_objects/0", "giftPotion"));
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
        f.events.dispatch(); // OnFrameEnd: the director runs the requested script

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

        PlayerControlComponent press;
        press.interactRequested = true;
        session->requestMapChange(kSecondMap); // F5 and E in one frame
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
        PlayerControlComponent input;
        input.move = {1.f, 0.f};

        for (int i = 0; i < 60; ++i)
            at60->tick(frame(1.0 / 60.0, 1), input); // 60 fps: one fixed step a frame
        for (int i = 0; i < 30; ++i)
            at30->tick(frame(1.0 / 30.0, 2), input); // 30 fps: two fixed steps a frame

        CHECK(playerX(*at60) > kSpawn.x);
        CHECK(playerX(*at30) == playerX(*at60));
        CHECK(playerX(*at60) == doctest::Approx(kSpawn.x + f60.config.playerSpeed).epsilon(0.001)); // 1 s of walking
    }

    TEST_CASE("a frame without a fixed step moves nothing, and still updates the camera")
    {
        Fixture f;
        auto session = f.makeSession();
        PlayerControlComponent input;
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

        PlayerControlComponent press;
        press.interactRequested = true;
        session->tick(frame(1.0 / 120.0, 0), press);
        CHECK(f.drain<InteractionRequested>().empty());

        session->tick(frame(1.0 / 30.0, 2), PlayerControlComponent{}); // two steps, one request
        CHECK(f.drain<InteractionRequested>().size() == 1);

        session->tick(frame(1.0 / 60.0, 1), PlayerControlComponent{});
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
        first->tick(frame(1.0 / 60.0), PlayerControlComponent{});
        first.reset(); // GameplayState::OnExit

        auto second = f.makeSession(); // GameplayState::OnEnter again
        Registry &registry = second->world().registry();
        CHECK(registry.alive(second->player()));
        CHECK(second->inventory().count(second->player(), "potion") == 0);
        CHECK(registry.get<CameraComponent>(second->camera())->followTarget == second->player());
    }
}
