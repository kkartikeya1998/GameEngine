// Tests for BodyRules (pokemon_rpg/ecs/collision/BodyRules.h): who is a mover, who passes
// whom (D181) and what can be stood on (D86). What they lead to is in CollisionQueryTests.
#include <doctest/doctest.h>

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"
#include "pokemon_rpg/ecs/battle/ReserveComponent.h"
#include "pokemon_rpg/ecs/collision/BodyRules.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"

namespace pokemon_rpg
{
using engine::CollisionComponent;
using engine::EntityID;
using engine::NullEntity;
using engine::Registry;

namespace
{
    EntityID addMover(Registry &registry)
    {
        const EntityID id = registry.create();
        registry.add<ElevationComponent>(id);
        return id;
    }
}

TEST_SUITE("BodyRules")
{
    TEST_CASE("a mover has an elevation, a prop has none")
    {
        Registry registry;
        CHECK(BodyRules::isMover(registry, addMover(registry)));
        CHECK_FALSE(BodyRules::isMover(registry, registry.create()));
        CHECK_FALSE(BodyRules::isMover(registry, NullEntity));
    }

    TEST_CASE("one in the battle and a mover outside it pass each other, whichever comes first")
    {
        Registry registry;
        const EntityID fighter = addMover(registry);
        registry.add<CombatantComponent>(fighter);
        const EntityID reserve = addMover(registry);
        registry.add<ReserveComponent>(reserve);
        const EntityID outsider = addMover(registry);
        const EntityID other = addMover(registry);
        const EntityID prop = registry.create();

        for (EntityID inBattle : {fighter, reserve})
        {
            CHECK(BodyRules::passEachOther(registry, inBattle, outsider));
            CHECK(BodyRules::passEachOther(registry, outsider, inBattle));
            CHECK_FALSE(BodyRules::passEachOther(registry, inBattle, prop));
            CHECK_FALSE(BodyRules::passEachOther(registry, prop, inBattle));
        }
        CHECK_FALSE(BodyRules::passEachOther(registry, fighter, reserve));
        CHECK_FALSE(BodyRules::passEachOther(registry, outsider, other));
        CHECK_FALSE(BodyRules::passEachOther(registry, outsider, prop));
    }

    TEST_CASE("only what is solid and no mover can be stood on")
    {
        Registry registry;
        const EntityID prop = registry.create();
        CHECK_FALSE(BodyRules::canStandOn(registry, prop)); // no collider
        registry.add<CollisionComponent>(prop, 0.f, 0.f, 16.f, 16.f);
        CHECK(BodyRules::canStandOn(registry, prop));
        registry.get<CollisionComponent>(prop)->solid = false;
        CHECK_FALSE(BodyRules::canStandOn(registry, prop));

        const EntityID mover = addMover(registry);
        registry.add<CollisionComponent>(mover, 0.f, 0.f, 16.f, 16.f);
        CHECK_FALSE(BodyRules::canStandOn(registry, mover));
    }
}

} // namespace pokemon_rpg
