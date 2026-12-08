// Tests for the session schedule (game/session/SessionSchedule.h), without a
// GameSession: the order table, and the schedule running against a bare
// registry. Guards against accidental reordering (ARCHITECTURE §5.3).
#include <doctest/doctest.h>

#include <memory>
#include <string_view>
#include <vector>

#include "TestAssets.h"
#include "TestPresenter.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/systems/AnimationSystem.h"
#include "engine/time/FrameTime.h"
#include "game/core/GameConfig.h"
#include "game/core/Random.h"
#include "game/domain/interaction/InteractionDirector.h"
#include "game/domain/interaction/InteractionFlags.h"
#include "game/domain/inventory/InventoryService.h"
#include "game/ecs/player/PlayerControlComponent.h"
#include "game/session/SessionNavigation.h"
#include "game/session/SessionSchedule.h"
#include "game/world/Map.h"

namespace
{
    using Names = std::vector<std::string_view>;

    struct Fixture
    {
        std::unique_ptr<AssetDatabase> assets = TestAssets::makeItemAssets();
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
        InventoryService inventory{registry, *assets, events, config.tileSize};
        TestPresenter presenter;
        InteractionFlags flags;
        InteractionDirector interactions{registry, *assets, events, inventory, presenter, flags};
        SessionNavigation navigation{map, registry};
        SessionContext ctx{registry, map,       navigation, intent, player,      camera, events,
                           config,   random,    animation,  grant,  interactions};
        SessionScheduler scheduler;

        Fixture() { buildSessionSchedule(scheduler); }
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
              Names{"PlayerMovement", "CreatureAI", "AIMovement", "Direction", "VelocityIntegration", "ItemPickup",
                    "InteractionDetect", "Lifetime", "ConsumeInputPresses"});
        CHECK(f.scheduler.order(Stage::Update) == Names{"InteractionDirector"});
        CHECK(f.scheduler.order(Stage::PostUpdate) == Names{"MovementAnimation", "FloatingText"});
        CHECK(f.scheduler.order(Stage::Presentation) == Names{"Animation", "Camera"});
        CHECK(f.scheduler.size() == 14);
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
        f.intent.move = {0.f, 1.f};

        f.scheduler.runFrame(f.ctx, frame(0));
        CHECK(f.intent.interactRequested);
        CHECK(f.intent.jumpRequested);

        f.scheduler.runFrame(f.ctx, frame(2));
        CHECK_FALSE(f.intent.interactRequested);
        CHECK_FALSE(f.intent.jumpRequested);
        CHECK(f.intent.move.y == 1.f); // held input is the caller's to overwrite
    }
}
