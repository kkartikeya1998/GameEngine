// Tests for ElevationQuery (pokemon_rpg/ecs/movement/ElevationQuery.h).
#include <doctest/doctest.h>

#include "engine/ecs/Registry.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"
#include "pokemon_rpg/ecs/movement/ElevationQuery.h"

namespace pokemon_rpg
{
using engine::EntityID;
using engine::Registry;

TEST_SUITE("ElevationQuery")
{
    TEST_CASE("zOf is the elevation's z")
    {
        Registry registry;
        const EntityID id = registry.create();
        registry.add<ElevationComponent>(id);
        CHECK(ElevationQuery::zOf(registry, id) == 0.f);
        registry.get<ElevationComponent>(id)->z = 24.f;
        CHECK(ElevationQuery::zOf(registry, id) == 24.f);
    }

    TEST_CASE("without an elevation it is on the ground")
    {
        Registry registry;
        CHECK(ElevationQuery::zOf(registry, registry.create()) == 0.f);
    }
}

} // namespace pokemon_rpg
