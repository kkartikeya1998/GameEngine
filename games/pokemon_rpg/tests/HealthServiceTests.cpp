// Tests for HealthService (pokemon_rpg/domain/health/HealthService.h, E04): the one
// writer of HealthComponent after spawn (D66).
#include <doctest/doctest.h>

#include "engine/ecs/Registry.h"
#include "pokemon_rpg/domain/health/HealthService.h"
#include "pokemon_rpg/ecs/health/HealthComponent.h"

namespace pokemon_rpg
{
using engine::EntityID;
using engine::Registry;

namespace
{
    struct Fixture
    {
        Registry registry;
        HealthService health{registry};

        EntityID withHP(int current, int max)
        {
            const EntityID id = registry.create();
            registry.add<HealthComponent>(id, current, max);
            return id;
        }

        const HealthComponent &hp(EntityID id) const { return *registry.get<HealthComponent>(id); }
    };
}

TEST_SUITE("HealthService")
{
    TEST_CASE("damage lowers HP, not below 0, and returns the HP lost")
    {
        Fixture f;
        const EntityID id = f.withHP(20, 20);
        CHECK(f.health.damage(id, 7) == 7);
        CHECK(f.hp(id).currentHP == 13);
        CHECK(f.health.damage(id, 50) == 13);
        CHECK(f.hp(id).currentHP == 0);
        CHECK(f.health.damage(id, 5) == 0);
        CHECK(f.hp(id).maxHP == 20);
    }

    TEST_CASE("heal raises HP, not above max, and returns the HP restored")
    {
        Fixture f;
        const EntityID id = f.withHP(5, 20);
        CHECK(f.health.heal(id, 10) == 10);
        CHECK(f.hp(id).currentHP == 15);
        CHECK(f.health.heal(id, 10) == 5);
        CHECK(f.hp(id).currentHP == 20);
        CHECK(f.health.heal(id, 10) == 0);
    }

    TEST_CASE("negative amounts count as 0")
    {
        Fixture f;
        const EntityID id = f.withHP(10, 20);
        CHECK(f.health.damage(id, -5) == 0);
        CHECK(f.health.heal(id, -5) == 0);
        CHECK(f.hp(id).currentHP == 10);
    }

    TEST_CASE("restore sets HP to max")
    {
        Fixture f;
        const EntityID id = f.withHP(0, 24);
        f.health.restore(id);
        CHECK(f.hp(id).currentHP == 24);
    }

    TEST_CASE("setMax keeps the damage taken when max rises")
    {
        Fixture f;
        const EntityID hurt = f.withHP(12, 19); // 7 damage
        f.health.setMax(hurt, 21);
        CHECK(f.hp(hurt).maxHP == 21);
        CHECK(f.hp(hurt).currentHP == 14);

        const EntityID full = f.withHP(19, 19);
        f.health.setMax(full, 21);
        CHECK(f.hp(full).currentHP == 21);
    }

    TEST_CASE("setMax keeps HP within the new max when it falls, and a living creature keeps 1")
    {
        Fixture f;
        const EntityID full = f.withHP(30, 30);
        f.health.setMax(full, 25);
        CHECK(f.hp(full).currentHP == 25);

        const EntityID low = f.withHP(2, 30);
        f.health.setMax(low, 25);
        CHECK(f.hp(low).currentHP == 1);

        const EntityID fainted = f.withHP(0, 30);
        f.health.setMax(fainted, 40);
        CHECK(f.hp(fainted).currentHP == 0);

        f.health.setMax(full, 0);
        CHECK(f.hp(full).maxHP == 1);
        CHECK(f.hp(full).currentHP == 1);
    }

    TEST_CASE("an entity without a HealthComponent is left alone")
    {
        Fixture f;
        const EntityID none = f.registry.create();
        CHECK(f.health.damage(none, 5) == 0);
        CHECK(f.health.heal(none, 5) == 0);
        f.health.restore(none);
        f.health.setMax(none, 10);
        CHECK_FALSE(f.registry.has<HealthComponent>(none));
    }
}

} // namespace pokemon_rpg
