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

    FrameTime frame(double dt)
    {
        FrameTime ft;
        ft.dt = dt;
        return ft;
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
