// Tests for InteractionSystem (pokemon_rpg/ecs/interaction/InteractionSystem.h): which
// interactable an interact press reaches. Of several, the nearest wins (S29, D39).
// And when walking into a touch interactable starts it (A10). Several in
// reach, and several options of one entity, are all requested (B04, D53).
// And when coming near a proximity option starts it (B05).
#include <doctest/doctest.h>

#include <string>
#include <utility>
#include <vector>

#include "engine/ecs/Registry.h"
#include "engine/events/EventBus.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/physics/SpatialIndex.h"
#include "pokemon_rpg/ecs/actor/ActorIntentComponent.h"
#include "pokemon_rpg/ecs/interaction/InteractionSystem.h"
#include "pokemon_rpg/ecs/interaction/InteractableComponent.h"
#include "pokemon_rpg/session/SessionSpatial.h"
#include "pokemon_rpg/world/Map.h"
#include "pokemon_rpg/events/InteractionEvents.h"

namespace pokemon_rpg
{
using engine::CollisionComponent;
using engine::EntityID;
using engine::EventBus;
using engine::PositionComponent;
using engine::Registry;
using engine::SpatialIndex;
using engine::Subscription;

namespace
{
    constexpr float T = 64.f;

    struct Fixture
    {
        Map map{10, 10, T};
        Registry registry;
        SpatialIndex index;
        EventBus events;
        EntityID player;
        std::vector<InteractionRequested> requests;
        Subscription sub = events.subscribe<InteractionRequested>(
            [this](const InteractionRequested &e) { requests.push_back(e); });

        Fixture()
        {
            player = box(5 * T, 5 * T, 32.f);
            registry.add<ActorIntentComponent>(player).interact = true;
        }

        // The player's intent, looked up each time (the only one in its pool).
        ActorIntentComponent &intent() { return *registry.get<ActorIntentComponent>(player); }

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

        EntityID touchable(float x, float y, const std::string &interaction)
        {
            EntityID id = box(x, y);
            registry.add<InteractableComponent>(id, interaction, InteractableComponent::Trigger::Touch);
            return id;
        }

        // An interactable with these options, by (interaction, label, trigger).
        EntityID offering(float x, float y, const std::string &name,
                          std::vector<InteractableComponent::Option> options)
        {
            EntityID id = box(x, y);
            InteractableComponent &interactable = registry.add<InteractableComponent>(id);
            interactable.name = name;
            interactable.options = std::move(options);
            return id;
        }

        void moveTo(EntityID id, float x, float y)
        {
            auto *pos = registry.get<PositionComponent>(id);
            pos->x = x;
            pos->y = y;
        }

        // An interactable whose only option is proximity, with a zone `radius` px around its box.
        EntityID near(float x, float y, const std::string &interaction, float radius)
        {
            return offering(x, y, "", {{interaction, "", InteractableComponent::Trigger::Proximity, {}, radius}});
        }

        // One step of the proximity path, and what it published.
        std::vector<InteractionRequested> approach()
        {
            requests.clear();
            InteractionSystem::updateProximity(registry, player, events);
            events.dispatch();
            return requests;
        }

        // One step of the touch path, and what it published.
        std::vector<InteractionRequested> touch()
        {
            requests.clear();
            InteractionSystem::updateTouch(registry, player, events);
            events.dispatch();
            return requests;
        }

        // Runs the system once and delivers what it published.
        std::vector<InteractionRequested> press()
        {
            SessionSpatial::rebuild(index, registry, map);
            requests.clear();
            InteractionSystem::update(registry, index, player, events);
            events.dispatch();
            return requests;
        }
    };
}

TEST_SUITE("InteractionSystem")
{
    TEST_CASE("the nearest overlapping interactable comes first, whatever its creation order")
    {
        Fixture f;
        // Player box: x 304..336, y 288..320. Both overlap the 8px reach.
        const EntityID farther = f.interactable(5 * T + 38.f, 5 * T, "farther"); // centre 38px right
        const EntityID nearer = f.interactable(5 * T - 30.f, 5 * T + 4.f, "nearer"); // centre ~30px left
        auto requests = f.press();
        REQUIRE(requests.size() == 1);
        REQUIRE(requests[0].candidates.size() == 2); // both in reach (B04)
        CHECK(requests[0].candidates[0].target == nearer);
        CHECK(requests[0].candidates[0].interactionId == "nearer");
        CHECK(requests[0].candidates[1].target == farther);
        CHECK(requests[0].actor == f.player);
        CHECK(farther.index < nearer.index); // the first in id order comes second: order isn't what decides
    }

    TEST_CASE("of equal distances the lower entity id comes first")
    {
        Fixture f;
        const EntityID left = f.interactable(5 * T - 34.f, 5 * T, "left");
        const EntityID right = f.interactable(5 * T + 34.f, 5 * T, "right");
        auto requests = f.press();
        REQUIRE(requests.size() == 1);
        REQUIRE(requests[0].candidates.size() == 2);
        CHECK(requests[0].candidates[0].target == (left.index < right.index ? left : right));
        CHECK(requests[0].candidates[1].target == (left.index < right.index ? right : left));
    }

    TEST_CASE("nothing is requested without a press, out of reach, or without an Interactable")
    {
        Fixture f;
        f.box(5 * T + 20.f, 5 * T); // overlaps, but not interactable
        f.interactable(8 * T, 8 * T, "far away");
        CHECK(f.press().empty());

        f.interactable(5 * T + 20.f, 5 * T, "close");
        f.intent().interact = false;
        CHECK(f.press().empty());
        f.intent().interact = true;
        CHECK(f.press().size() == 1);
    }

    TEST_CASE("a player without an ActorIntentComponent doesn't interact")
    {
        Fixture f;
        f.interactable(5 * T + 20.f, 5 * T, "close");
        f.registry.remove<ActorIntentComponent>(f.player);
        CHECK(f.press().empty());
    }

    TEST_CASE("an interactable just within the reach margin is found, one just beyond is not")
    {
        Fixture f;
        // Player box right edge at 336; reach extends 8px to 344. A 32px box's left edge is x - 16.
        const EntityID within = f.interactable(344.f + 16.f - 1.f, 5 * T, "within");
        auto requests = f.press();
        REQUIRE(requests.size() == 1);
        REQUIRE(requests[0].candidates.size() == 1);
        CHECK(requests[0].candidates[0].target == within);

        f.registry.get<PositionComponent>(within)->x = 344.f + 16.f + 1.f;
        CHECK(f.press().empty());
    }

    TEST_CASE("walking into a touch interactable requests it once, and again only after leaving it")
    {
        Fixture f;
        const EntityID sign = f.touchable(8 * T, 8 * T, "sign");
        CHECK(f.touch().empty()); // the player is outside: armed

        f.moveTo(f.player, 8 * T + 10.f, 8 * T);
        auto requests = f.touch();
        REQUIRE(requests.size() == 1);
        REQUIRE(requests[0].candidates.size() == 1);
        CHECK(requests[0].candidates[0].target == sign);
        CHECK(requests[0].candidates[0].interactionId == "sign");
        CHECK(requests[0].actor == f.player);
        CHECK(f.touch().empty()); // still inside

        f.moveTo(f.player, 5 * T, 5 * T);
        CHECK(f.touch().empty());
        f.moveTo(f.player, 8 * T, 8 * T);
        CHECK(f.touch().size() == 1);
    }

    TEST_CASE("a player who is inside a touch interactable from the start must leave it first")
    {
        Fixture f;
        f.touchable(5 * T, 5 * T, "sign"); // where the player stands
        CHECK(f.touch().empty());
        CHECK(f.touch().empty());
        f.moveTo(f.player, 2 * T, 2 * T);
        CHECK(f.touch().empty());
        f.moveTo(f.player, 5 * T, 5 * T);
        CHECK(f.touch().size() == 1);
    }

    TEST_CASE("the interact key doesn't start a touch interactable, and walking in doesn't start a press one")
    {
        Fixture f;
        f.touchable(5 * T + 20.f, 5 * T, "touched");
        CHECK(f.press().empty());

        Fixture g;
        g.interactable(8 * T, 8 * T, "pressed");
        CHECK(g.touch().empty());
        g.moveTo(g.player, 8 * T, 8 * T);
        CHECK(g.touch().empty());
    }

    TEST_CASE("of touch interactables entered in the same step, only the lower id is requested")
    {
        Fixture f;
        const EntityID first = f.touchable(8 * T - 10.f, 8 * T, "first");
        const EntityID second = f.touchable(8 * T + 10.f, 8 * T, "second");
        REQUIRE(first.index < second.index);
        CHECK(f.touch().empty());
        f.moveTo(f.player, 8 * T, 8 * T);
        auto requests = f.touch();
        REQUIRE(requests.size() == 1);
        REQUIRE(requests[0].candidates.size() == 1);
        CHECK(requests[0].candidates[0].target == first);
        CHECK(f.touch().empty()); // both were entered: neither fires until the player leaves
    }

    TEST_CASE("every press option of an entity in reach is a candidate, in option order, labelled with the name")
    {
        Fixture f;
        using Trigger = InteractableComponent::Trigger;
        const EntityID bulbasaur = f.offering(5 * T + 20.f, 5 * T, "Bulbasaur",
                                              {{"battle", "Battle", Trigger::Press, {}},
                                               {"ambush", "Ambush", Trigger::Touch, {}},
                                               {"pet", "", Trigger::Press, {}}});
        f.registry.get<InteractableComponent>(bulbasaur)->targetKey = "route/bulbasaur";
        auto requests = f.press();
        REQUIRE(requests.size() == 1);
        CHECK(requests[0].actor == f.player);
        const auto &candidates = requests[0].candidates;
        REQUIRE(candidates.size() == 2); // the touch option isn't started by the key
        CHECK(candidates[0].target == bulbasaur);
        CHECK(candidates[0].interactionId == "battle");
        CHECK(candidates[0].targetKey == "route/bulbasaur");
        CHECK(candidates[0].label == "Bulbasaur: Battle");
        CHECK(candidates[1].interactionId == "pet");
        CHECK(candidates[1].label == "Bulbasaur: pet"); // no label: the interaction id
    }

    TEST_CASE("candidates of several entities in reach come nearest entity first")
    {
        Fixture f;
        using Trigger = InteractableComponent::Trigger;
        const EntityID farther = f.offering(5 * T + 38.f, 5 * T, "Fox",
                                            {{"trade", "Trade", Trigger::Press, {}}, {"talk", "Talk", Trigger::Press, {}}});
        const EntityID nearer = f.interactable(5 * T - 30.f, 5 * T + 4.f, "sign");
        auto requests = f.press();
        REQUIRE(requests.size() == 1);
        const auto &candidates = requests[0].candidates;
        REQUIRE(candidates.size() == 3);
        CHECK(candidates[0].target == nearer);
        CHECK(candidates[0].label == "sign"); // no name, no label: the interaction id
        CHECK(candidates[1].target == farther);
        CHECK(candidates[1].label == "Fox: Trade");
        CHECK(candidates[2].label == "Fox: Talk");
    }

    TEST_CASE("each touch option has its own enter rule, and a touch requests one candidate")
    {
        Fixture f;
        using Trigger = InteractableComponent::Trigger;
        const EntityID gate = f.offering(8 * T, 8 * T, "Gate",
                                         {{"read", "Read", Trigger::Press, {}},
                                          {"enter", "", Trigger::Touch, {}},
                                          {"alarm", "", Trigger::Touch, {}}});
        CHECK(f.touch().empty()); // outside: both touch options armed

        f.moveTo(f.player, 8 * T, 8 * T);
        auto requests = f.touch();
        REQUIRE(requests.size() == 1);
        REQUIRE(requests[0].candidates.size() == 1); // the first entered option
        CHECK(requests[0].candidates[0].target == gate);
        CHECK(requests[0].candidates[0].interactionId == "enter");
        CHECK(requests[0].candidates[0].label == "Gate: enter");
        CHECK(f.touch().empty()); // both were entered: neither fires again until the player leaves

        // Each option keeps its own state: arming only the alarm fires only it.
        f.registry.get<InteractableComponent>(gate)->options[2].contact.armed = true;
        requests = f.touch();
        REQUIRE(requests.size() == 1);
        CHECK(requests[0].candidates[0].interactionId == "alarm");
    }

    TEST_CASE("coming within the radius of a proximity option requests it once, and again only after leaving")
    {
        Fixture f;
        // Its box: x 496..528 (feet at 8T). With a 32px radius the zone starts at x 464.
        const EntityID bulbasaur = f.near(8 * T, 5 * T, "ambush", 32.f);
        CHECK(f.approach().empty()); // the player (box right edge 336) is outside: armed

        f.moveTo(f.player, 440.f, 5 * T); // right edge 456: near, not yet in the zone
        CHECK(f.approach().empty());
        f.moveTo(f.player, 460.f, 5 * T); // right edge 476: in the zone, not touching the box
        auto requests = f.approach();
        REQUIRE(requests.size() == 1);
        REQUIRE(requests[0].candidates.size() == 1);
        CHECK(requests[0].candidates[0].target == bulbasaur);
        CHECK(requests[0].candidates[0].interactionId == "ambush");
        CHECK(requests[0].actor == f.player);
        CHECK(f.approach().empty()); // still inside

        f.moveTo(f.player, 5 * T, 5 * T);
        CHECK(f.approach().empty());
        f.moveTo(f.player, 460.f, 5 * T);
        CHECK(f.approach().size() == 1);
    }

    TEST_CASE("a player who starts inside a proximity zone must leave it first")
    {
        Fixture f;
        f.near(5 * T + 60.f, 5 * T, "ambush", 64.f); // the zone covers the player
        CHECK(f.approach().empty());
        CHECK(f.approach().empty());
        f.moveTo(f.player, 1 * T, 1 * T);
        CHECK(f.approach().empty());
        f.moveTo(f.player, 5 * T, 5 * T);
        CHECK(f.approach().size() == 1);
    }

    TEST_CASE("a proximity option is started neither by the key nor by touch, and a press option not by coming near")
    {
        Fixture f;
        f.near(5 * T + 20.f, 5 * T, "ambush", 64.f);
        CHECK(f.press().empty());
        CHECK(f.touch().empty());
        f.moveTo(f.player, 1 * T, 1 * T);
        CHECK(f.touch().empty());
        f.moveTo(f.player, 5 * T, 5 * T);
        CHECK(f.touch().empty()); // walked in: only proximity reacts
        CHECK(f.approach().empty()); // unarmed: approach() never saw the player outside

        Fixture g;
        g.interactable(8 * T, 8 * T, "pressed");
        CHECK(g.approach().empty());
        g.moveTo(g.player, 8 * T, 8 * T);
        CHECK(g.approach().empty());
    }
}

} // namespace pokemon_rpg
