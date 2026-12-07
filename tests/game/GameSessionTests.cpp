// Tests for GameSession (game/session/GameSession.h), built from fixtures:
// session.json (a "grass" tile, a "player" archetype with a collision box)
// plus items.json, and the maps under fixtures/session_maps/ (910: 20x12,
// 911: 10x8, all grass).
#include <doctest/doctest.h>

#include <memory>
#include <string>
#include <type_traits>
#include <vector>

#include "TestAssets.h"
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
        EventQueue<GameEvent> events;
        GameConfig config = testConfig();
        Random random{1};

        SessionDeps deps() { return SessionDeps{*assets, events, config, random, TestAssets::fixture("session_maps")}; }

        std::unique_ptr<GameSession> makeSession(SpawnPoint spawn = kSpawn)
        {
            return std::make_unique<GameSession>(deps(), kStartMap, spawn);
        }

        template <typename E>
        std::vector<E> drain()
        {
            std::vector<E> out;
            events.Drain([&](const auto &e)
                         {
                if constexpr (std::is_same_v<std::decay_t<decltype(e)>, E>)
                    out.push_back(e); });
            return out;
        }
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
        const auto picked = f.drain<ItemPickedUp>();
        REQUIRE(picked.size() == 1);
        CHECK(picked[0].owner == session->player());
        CHECK(picked[0].quantity == 2);
    }

    TEST_CASE("interact next to an interactable queues InteractionRequested during tick")
    {
        Fixture f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();
        EntityID sign = spawnAtPlayer(*session);
        registry.add<InteractableComponent>(sign, "giftPotion");
        registry.add<CollisionComponent>(sign, -8.f, -16.f, 16.f, 16.f, false);

        PlayerControlComponent input;
        input.interactRequested = true;
        session->tick(frame(1.0 / 60.0), input);

        const auto requests = f.drain<InteractionRequested>();
        REQUIRE(requests.size() == 1);
        CHECK(requests[0].actor == session->player());
        CHECK(requests[0].target == sign);
        CHECK(requests[0].interactionId == "giftPotion");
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

    TEST_CASE("changeMap reloads the world and re-resolves the player and camera")
    {
        Fixture f;
        auto session = f.makeSession();
        Registry &registry = session->world().registry();
        EntityID stray = spawnAtPlayer(*session);
        const ItemGrantFn grant = session->itemGrant();
        REQUIRE(grant(session->player(), "potion", 1));

        session->changeMap(kSecondMap, SpawnPoint{100.f, 100.f});

        CHECK(session->activeMap().getWidth() == 10);
        CHECK(session->activeMap().getHeight() == 8);
        CHECK_FALSE(registry.alive(stray)); // registry.clear() ran
        REQUIRE(registry.alive(session->player()));
        REQUIRE(registry.alive(session->camera()));
        const auto *pos = registry.get<PositionComponent>(session->player());
        REQUIRE(pos != nullptr);
        CHECK(pos->x == 100.f);
        CHECK(pos->y == 100.f);
        const auto *cam = registry.get<CameraComponent>(session->camera());
        REQUIRE(cam != nullptr);
        CHECK(cam->followTarget == session->player());

        // The respawned player is a new entity with a fresh inventory, and the
        // service still works against the same registry.
        CHECK(session->inventory().count(session->player(), "potion") == 0);
        CHECK(grant(session->player(), "potion", 1));
        CHECK(session->inventory().count(session->player(), "potion") == 1);

        // Ticking after the reload uses the new ids.
        session->tick(frame(1.0 / 60.0), PlayerControlComponent{});
        CHECK(cam->centerX == 320.f); // map 911 (640x512) is smaller than the view: centred on the world
        CHECK(cam->centerY == 256.f);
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
