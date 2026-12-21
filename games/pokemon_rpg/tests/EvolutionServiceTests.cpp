// Tests for EvolutionService (pokemon_rpg/domain/progression/EvolutionService.h, E08):
// what an evolution can be, and what commit and cancel change.
// Fixtures: fixtures/creatures/ (types, Tackle, bulbasaur) and
// fixtures/evolving/ ("larva", normal, mediumFast, evolves into "moth", grass
// and fire, at 7). The forms are recorded, not applied.
#include <doctest/doctest.h>

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "TestAssets.h"
#include "TestEvents.h"
#include "engine/assets/AssetDatabase.h"
#include "engine/ecs/Registry.h"
#include "engine/events/EventBus.h"
#include "pokemon_rpg/content/metadata/Species.h"
#include "pokemon_rpg/content/metadata/TypeInfo.h"
#include "pokemon_rpg/domain/health/HealthService.h"
#include "pokemon_rpg/domain/progression/EvolutionService.h"
#include "pokemon_rpg/ecs/battle/CreatureComponent.h"
#include "pokemon_rpg/ecs/battle/CreatureStats.h"
#include "pokemon_rpg/ecs/battle/Experience.h"
#include "pokemon_rpg/ecs/battle/ExperienceComponent.h"
#include "pokemon_rpg/ecs/battle/StatsComponent.h"
#include "pokemon_rpg/ecs/graphics/SpriteFlashComponent.h"
#include "pokemon_rpg/ecs/health/HealthComponent.h"
#include "pokemon_rpg/events/ProgressionEvents.h"

namespace pokemon_rpg
{
using engine::AssetDatabase;
using engine::AssetHandle;
using engine::EntityID;
using engine::EventBus;
using engine::Registry;

namespace
{
    struct Fixture
    {
        std::unique_ptr<AssetDatabase> assets = TestAssets::makeAssets({"creatures", "evolving"});
        Registry registry;
        EventBus events;
        HealthService health{registry};
        std::vector<std::pair<EntityID, std::string>> forms; // every form applied, in order
        EvolutionService evolution{registry, health, *assets, events,
                                   [this](EntityID entity, const std::string &species)
                                   { forms.emplace_back(entity, species); }};

        // A creature as the "creature" component makes it, `damage` HP below its max.
        EntityID creature(const char *species, int level, int damage = 0)
        {
            const EntityID id = registry.create();
            const AssetHandle<Species> handle = assets->handle<Species>(species);
            const Species &data = assets->get(handle);
            const CreatureStatValues stats = CreatureStats::at(data.base, level);
            registry.add<CreatureComponent>(id, handle, level);
            registry.add<ExperienceComponent>(id, Experience::at(data.growth, level) + 3);
            StatsComponent &battle =
                registry.add<StatsComponent>(id, stats.attack, stats.defense, stats.spAttack, stats.spDefense, stats.speed);
            battle.types[0] = assets->handle<TypeInfo>(data.types[0]);
            registry.add<HealthComponent>(id, stats.maxHP - damage, stats.maxHP);
            return id;
        }

        AssetHandle<Species> species(const char *id) const { return assets->handle<Species>(id); }
    };
}

TEST_SUITE("EvolutionService")
{
    TEST_CASE("prepare names the evolution of a creature at or past its level, and nothing otherwise")
    {
        Fixture f;
        const auto view = f.evolution.prepare(f.creature("larva", 7));
        REQUIRE(view.has_value());
        CHECK(view->from == f.species("larva"));
        CHECK(view->into == f.species("moth"));
        CHECK(view->fromName == "Larva");
        CHECK(view->intoName == "Moth");
        CHECK(f.evolution.prepare(f.creature("larva", 12)).has_value());

        CHECK_FALSE(f.evolution.prepare(f.creature("larva", 6)).has_value());    // below the level
        CHECK_FALSE(f.evolution.prepare(f.creature("moth", 30)).has_value());    // no evolution
        CHECK_FALSE(f.evolution.prepare(f.creature("bulbasaur", 30)).has_value()); // none in this fixture
        CHECK_FALSE(f.evolution.prepare(f.registry.create()).has_value());        // no creature
        CHECK_FALSE(f.evolution.prepare(EntityID{}).has_value());
    }

    TEST_CASE("commit changes the species, stats and types at the same level, raises the max HP keeping the "
              "damage, puts the new form on and publishes Evolved once")
    {
        Fixture f;
        const EntityID larva = f.creature("larva", 7, 5);
        const int exp = f.registry.get<ExperienceComponent>(larva)->exp;
        f.evolution.setWhite(larva, 1.f);

        REQUIRE(f.evolution.commit(larva));

        const CreatureStatValues moth = CreatureStats::at(f.assets->get(f.species("moth")).base, 7);
        const CreatureComponent creature = *f.registry.get<CreatureComponent>(larva);
        CHECK(creature.species == f.species("moth"));
        CHECK(creature.level == 7);
        CHECK(f.registry.get<ExperienceComponent>(larva)->exp == exp);
        const StatsComponent stats = *f.registry.get<StatsComponent>(larva);
        CHECK(stats.attack == moth.attack);
        CHECK(stats.speed == moth.speed);
        CHECK(stats.types[0] == f.assets->handle<TypeInfo>("grass"));
        CHECK(stats.types[1] == f.assets->handle<TypeInfo>("fire"));
        const HealthComponent health = *f.registry.get<HealthComponent>(larva);
        CHECK(health.maxHP == moth.maxHP);
        CHECK(health.currentHP == moth.maxHP - 5);
        CHECK(f.forms == std::vector<std::pair<EntityID, std::string>>{{larva, "moth"}});
        CHECK_FALSE(f.registry.has<SpriteFlashComponent>(larva));

        const auto evolved = TestEvents::drain<Evolved>(f.events);
        REQUIRE(evolved.size() == 1);
        CHECK(evolved[0].entity == larva);
        CHECK(evolved[0].from == f.species("larva"));
        CHECK(evolved[0].into == f.species("moth"));

        CHECK_FALSE(f.evolution.commit(larva)); // moth doesn't evolve
        CHECK(TestEvents::drain<Evolved>(f.events).empty());
    }

    TEST_CASE("commit changes nothing for a creature below its level")
    {
        Fixture f;
        const EntityID larva = f.creature("larva", 6);
        CHECK_FALSE(f.evolution.commit(larva));
        CHECK(f.registry.get<CreatureComponent>(larva)->species == f.species("larva"));
        CHECK(f.forms.empty());
        CHECK(TestEvents::drain<Evolved>(f.events).empty());
    }

    TEST_CASE("setWhite and showForm drive the look - cancel puts the old form back and removes the flash")
    {
        Fixture f;
        const EntityID larva = f.creature("larva", 8);
        f.evolution.setWhite(larva, 0.25f);
        REQUIRE(f.registry.has<SpriteFlashComponent>(larva));
        CHECK(f.registry.get<SpriteFlashComponent>(larva)->white == 0.25f);
        f.evolution.setWhite(larva, 2.f);
        CHECK(f.registry.get<SpriteFlashComponent>(larva)->white == 1.f);

        f.evolution.showForm(larva, true);
        f.evolution.showForm(larva, false);
        f.evolution.cancel(larva);
        CHECK(f.forms == std::vector<std::pair<EntityID, std::string>>{{larva, "moth"}, {larva, "larva"}, {larva, "larva"}});
        CHECK_FALSE(f.registry.has<SpriteFlashComponent>(larva));
        CHECK(f.registry.get<CreatureComponent>(larva)->species == f.species("larva"));
        CHECK(TestEvents::drain<Evolved>(f.events).empty());
    }
}

} // namespace pokemon_rpg
