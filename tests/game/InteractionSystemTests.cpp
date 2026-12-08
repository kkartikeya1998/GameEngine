// Tests for InteractionSystem (game/ecs/interaction/InteractionSystem.h): which
// interactable an interact press reaches. Of several, the nearest wins (S29, D39).
#include <doctest/doctest.h>

#include <string>
#include <vector>

#include "engine/ecs/Registry.h"
#include "engine/events/EventBus.h"
#include "game/ecs/interaction/InteractionSystem.h"
#include "game/session/SessionSpatial.h"
#include "game/world/Map.h"
#include "game/world/SpatialIndex.h"

namespace
{
    constexpr float T = 64.f;

    struct Fixture
    {
        Map map{10, 10, T};
        Registry registry;
        SpatialIndex index;
        EventBus events;
        PlayerControlComponent control;
        EntityID player;
        std::vector<InteractionRequested> requests;
        Subscription sub = events.subscribe<InteractionRequested>(
            [this](const InteractionRequested &e) { requests.push_back(e); });

        Fixture()
        {
            player = box(5 * T, 5 * T, 32.f);
            control.interactRequested = true;
        }

        // An entity whose 32px (or `size`) box has its feet at (x, y).
        EntityID box(float x, float y, float size = 32.f)
        {
            EntityID id = registry.create();
            registry.add<PositionComponent>(id, x, y);
            registry.add<CollisionComponent>(id, 0.f, 0.f, size, size);
            return id;
        }

        EntityID interactable(float x, float y, const std::string &interaction)
        {
            EntityID id = box(x, y);
            registry.add<InteractableComponent>(id, interaction);
            return id;
        }

        // Runs the system once and delivers what it published.
        std::vector<InteractionRequested> press()
        {
            SessionSpatial::rebuild(index, registry, map);
            requests.clear();
            InteractionSystem::Update(registry, index, player, events, control);
            events.dispatch();
            return requests;
        }
    };
}

TEST_SUITE("InteractionSystem")
{
    TEST_CASE("the nearest overlapping interactable wins, whatever its creation order")
    {
        Fixture f;
        // Player box: x 304..336, y 288..320. Both overlap the 8px reach.
        const EntityID farther = f.interactable(5 * T + 38.f, 5 * T, "farther"); // centre 38px right
        const EntityID nearer = f.interactable(5 * T - 30.f, 5 * T + 4.f, "nearer"); // centre ~30px left
        auto requests = f.press();
        REQUIRE(requests.size() == 1);
        CHECK(requests[0].target == nearer);
        CHECK(requests[0].interactionId == "nearer");
        CHECK(requests[0].actor == f.player);
        CHECK(farther.index < nearer.index); // the first in id order loses: order isn't what decides
    }

    TEST_CASE("equal distances go to the lower entity id")
    {
        Fixture f;
        const EntityID left = f.interactable(5 * T - 34.f, 5 * T, "left");
        const EntityID right = f.interactable(5 * T + 34.f, 5 * T, "right");
        auto requests = f.press();
        REQUIRE(requests.size() == 1);
        CHECK(requests[0].target == (left.index < right.index ? left : right));
    }

    TEST_CASE("nothing is requested without a press, out of reach, or without an Interactable")
    {
        Fixture f;
        f.box(5 * T + 20.f, 5 * T); // overlaps, but not interactable
        f.interactable(8 * T, 8 * T, "far away");
        CHECK(f.press().empty());

        f.interactable(5 * T + 20.f, 5 * T, "close");
        f.control.interactRequested = false;
        CHECK(f.press().empty());
        f.control.interactRequested = true;
        CHECK(f.press().size() == 1);
    }

    TEST_CASE("an interactable just within the reach margin is found, one just beyond is not")
    {
        Fixture f;
        // Player box right edge at 336; reach extends 8px to 344. A 32px box's left edge is x - 16.
        const EntityID within = f.interactable(344.f + 16.f - 1.f, 5 * T, "within");
        auto requests = f.press();
        REQUIRE(requests.size() == 1);
        CHECK(requests[0].target == within);

        f.registry.get<PositionComponent>(within)->x = 344.f + 16.f + 1.f;
        CHECK(f.press().empty());
    }
}
