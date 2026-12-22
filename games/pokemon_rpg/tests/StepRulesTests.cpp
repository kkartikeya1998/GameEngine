// Tests for StepRules (pokemon_rpg/ecs/movement/StepRules.h, D239): what is asked, against a
// fake INavigationQuery, and who lets a step out, against the session's real one.
#include <doctest/doctest.h>

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/physics/SpatialIndex.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"
#include "pokemon_rpg/ecs/movement/StepRules.h"
#include "pokemon_rpg/session/SessionNavigation.h"
#include "pokemon_rpg/session/SessionSpatial.h"
#include "pokemon_rpg/world/Map.h"

namespace pokemon_rpg
{
using engine::AABB;
using engine::CollisionComponent;
using engine::EntityID;
using engine::PositionComponent;
using engine::Registry;
using engine::SpatialIndex;
using engine::Volume;
using engine::ZSpan;

namespace
{
    // Allows everything, unless told otherwise, and counts the questions about tiles.
    struct FakeNavigation final : INavigationQuery
    {
        bool bounds = true;
        bool passable = true;
        bool blocked = false;     // for one who is put there
        bool stepBlocked = false; // for one who goes there
        mutable int tilesAsked = 0;

        bool inBounds(const AABB &) const override { return bounds; }
        bool isPassable(const AABB &, Traversal) const override
        {
            ++tilesAsked;
            return passable;
        }
        bool isBlocked(const Volume &, EntityID) const override { return blocked; }
        bool isStepBlocked(const Volume &, const Volume &, EntityID) const override { return stepBlocked; }
        Floor floorUnder(const Volume &, EntityID) const override { return {}; }
    };

    // A 16 x 16 box, 32 px tall, with its top left corner at (x, y).
    Volume boxAt(float x, float y) { return Volume{AABB{x, y, 16.f, 16.f}, ZSpan{0.f, 32.f}}; }

    const Volume kFrom = boxAt(0.f, 0.f);
    const Volume kTo = boxAt(4.f, 0.f);
    constexpr Traversal kWalking = Traversal::Walking;
}

TEST_SUITE("StepRules")
{
    TEST_CASE("a place is free if the map, its tiles and the others allow it, and each can refuse")
    {
        FakeNavigation nav;
        CHECK(StepRules::isFree(nav, kFrom, kTo, EntityID{}, kWalking));
        CHECK(StepRules::isFree(nav, kTo, EntityID{}, kWalking));

        SUBCASE("the map's edge") { nav.bounds = false; }
        SUBCASE("a tile") { nav.passable = false; }
        SUBCASE("somebody") { nav.blocked = nav.stepBlocked = true; }
        CHECK_FALSE(StepRules::isFree(nav, kFrom, kTo, EntityID{}, kWalking));
        CHECK_FALSE(StepRules::isFree(nav, kTo, EntityID{}, kWalking));
    }

    TEST_CASE("a step asks who is in its way as a step, a place as a place")
    {
        FakeNavigation nav;
        nav.blocked = true;
        CHECK(StepRules::isFree(nav, kFrom, kTo, EntityID{}, kWalking));
        CHECK_FALSE(StepRules::isFree(nav, kTo, EntityID{}, kWalking));

        nav.blocked = false;
        nav.stepBlocked = true;
        CHECK_FALSE(StepRules::isFree(nav, kFrom, kTo, EntityID{}, kWalking));
        CHECK(StepRules::isFree(nav, kTo, EntityID{}, kWalking));
    }

    TEST_CASE("no tile is asked for off the map")
    {
        FakeNavigation nav;
        nav.bounds = false;
        CHECK_FALSE(StepRules::isFree(nav, kFrom, kTo, EntityID{}, kWalking));
        CHECK_FALSE(StepRules::isFree(nav, kTo, EntityID{}, kWalking));
        CHECK(nav.tilesAsked == 0);
    }

    TEST_CASE("a mover overlapped at the start lets a step out but is in the way of a place, a prop is in the way of both")
    {
        Map map{10, 10, 64.f};
        Registry registry;
        SpatialIndex index;
        const SessionNavigation nav{map, registry, index};
        const EntityID self = registry.create();
        // x 100..132, y 100..132, 40 px tall.
        const EntityID other = registry.create();
        registry.add<PositionComponent>(other, 116.f, 132.f);
        registry.add<CollisionComponent>(other, 0.f, 0.f, 32.f, 32.f).sizeZ = 40.f;

        bool mover = false;
        SUBCASE("a mover")
        {
            mover = true;
            registry.add<ElevationComponent>(other);
        }
        SUBCASE("a prop") {}
        SessionSpatial::rebuild(index, registry, map);

        const Volume inside = boxAt(120.f, 108.f);
        const Volume further = boxAt(124.f, 108.f); // still inside
        CHECK(StepRules::isFree(nav, inside, further, self, kWalking) == mover);
        CHECK_FALSE(StepRules::isFree(nav, further, self, kWalking));

        // From outside both are in the way, and past them the place is free.
        const Volume outside = boxAt(140.f, 108.f);
        CHECK_FALSE(StepRules::isFree(nav, outside, further, self, kWalking));
        CHECK(StepRules::isFree(nav, inside, outside, self, kWalking));
        CHECK(StepRules::isFree(nav, outside, self, kWalking));
    }
}

} // namespace pokemon_rpg
