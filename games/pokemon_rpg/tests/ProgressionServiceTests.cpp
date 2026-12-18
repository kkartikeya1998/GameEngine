// Tests for ProgressionService (pokemon_rpg/domain/progression/ProgressionService.h,
// E05): exp from defeated wild opponents and those of a team, level ups with stats and max HP.
// E08: the pending evolution mark and its check. Fixtures:
// tests/game/fixtures/creatures/ (bulbasaur and charmander, both mediumFast
// with baseExp 50) and fixtures/evolution/ (seed -> sprout at 7 -> bloom at 10,
// mediumSlow).
#include <doctest/doctest.h>

#include <memory>
#include <vector>

#include "TestAssets.h"
#include "TestEvents.h"
#include "TestPresenter.h"
#include "engine/assets/AssetDatabase.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/events/EventBus.h"
#include "pokemon_rpg/content/metadata/Species.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/domain/health/HealthService.h"
#include "pokemon_rpg/domain/progression/EvolutionService.h"
#include "pokemon_rpg/domain/progression/ProgressionService.h"
#include "pokemon_rpg/ecs/battle/CreatureComponent.h"
#include "pokemon_rpg/ecs/battle/CreatureStats.h"
#include "pokemon_rpg/ecs/battle/Experience.h"
#include "pokemon_rpg/ecs/battle/ExperienceComponent.h"
#include "pokemon_rpg/ecs/battle/StatsComponent.h"
#include "pokemon_rpg/ecs/health/HealthComponent.h"
#include "pokemon_rpg/events/BattleEvents.h"
#include "pokemon_rpg/events/ProgressionEvents.h"

namespace pokemon_rpg
{
using engine::AssetDatabase;
using engine::AssetHandle;
using engine::EntityID;
using engine::EventBus;
using engine::PositionComponent;
using engine::Registry;
using engine::Subscription;
using engine::Vec2f;

namespace
{
    struct Fixture
    {
        GameConfig config;
        std::unique_ptr<AssetDatabase> assets = TestAssets::makeAssets({"creatures", "evolution"});
        Registry registry;
        EventBus events;
        HealthService health{registry};
        TestPresenter presenter;
        EvolutionService evolution{registry, health, *assets, events, [](EntityID, const std::string &) {}};
        ProgressionService progression{registry, health, evolution, presenter, *assets, events, config};
        EntityID player = creature("bulbasaur", 5);

        // A creature as the "creature" component makes it: at the start of its level.
        EntityID creature(const char *species, int level)
        {
            const EntityID id = registry.create();
            const AssetHandle<Species> handle = assets->handle<Species>(species);
            const Species &data = assets->get(handle);
            const CreatureStatValues stats = CreatureStats::at(data.base, level);
            registry.add<PositionComponent>(id, 64.f, 32.f);
            registry.add<CreatureComponent>(id, handle, level);
            registry.add<ExperienceComponent>(id, Experience::at(data.growth, level));
            registry.add<StatsComponent>(id, stats.attack, stats.defense, stats.spAttack, stats.spDefense, stats.speed);
            registry.add<HealthComponent>(id, stats.maxHP, stats.maxHP);
            return id;
        }

        OpponentDefeated defeated(int level = 5, bool wild = true) const
        {
            return OpponentDefeated{player, EntityID{}, assets->handle<Species>("charmander"), level, wild};
        }

        int exp() const { return registry.get<ExperienceComponent>(player)->exp; }
        int level() const { return registry.get<CreatureComponent>(player)->level; }
    };
}

TEST_SUITE("ProgressionService")
{
    TEST_CASE("a defeated wild Pokemon gives the player its yield")
    {
        Fixture f;
        CHECK(f.exp() == 125); // level 5 on mediumFast
        f.events.publish(f.defeated(5));
        const auto gained = TestEvents::drain<ExperienceGained>(f.events);
        REQUIRE(gained.size() == 1);
        CHECK(gained[0].entity == f.player);
        CHECK(gained[0].amount == 35); // 50 * 5 / 7
        CHECK(gained[0].position == Vec2f{64.f, 32.f});
        CHECK(f.exp() == 160);
        CHECK(f.level() == 5); // level 6 starts at 216
    }

    TEST_CASE("a defeated Pokemon of a led team gives as much as a wild one (D153)")
    {
        Fixture f;
        OpponentDefeated member = f.defeated(5, false);
        member.team = true;
        f.events.publish(member);
        const auto gained = TestEvents::drain<ExperienceGained>(f.events);
        REQUIRE(gained.size() == 1);
        CHECK(gained[0].amount == 35); // 50 * 5 / 7
        CHECK(f.exp() == 160);
    }

    TEST_CASE("the end of a battle, however it ends, and a tame opponent give nothing")
    {
        Fixture f;
        for (const BattleOutcome outcome :
             {BattleOutcome::Won, BattleOutcome::Lost, BattleOutcome::Fled, BattleOutcome::Aborted})
            f.events.publish(BattleEnded{f.player, outcome});
        f.events.publish(f.defeated(5, false));
        OpponentDefeated noSpecies = f.defeated(5);
        noSpecies.species = {};
        f.events.publish(noSpecies);
        CHECK(TestEvents::drain<ExperienceGained>(f.events).empty());
        CHECK(f.exp() == 125);
    }

    TEST_CASE("exp is kept when the battle is lost after a defeat (D131)")
    {
        Fixture f;
        f.events.publish(f.defeated(5));
        f.events.publish(BattleEnded{f.player, BattleOutcome::Lost});
        f.events.dispatch();
        CHECK(f.exp() == 160);
    }

    TEST_CASE("experience.scale multiplies the yield, rounded down, at least 1")
    {
        Fixture f;
        f.config.experience.scale = 2.5f;
        f.events.publish(f.defeated(5)); // 35 * 2.5
        f.events.dispatch();
        CHECK(f.exp() == 125 + 87);

        f.config.experience.scale = 0.001f;
        f.events.publish(f.defeated(1));
        f.events.dispatch();
        CHECK(f.exp() == 125 + 87 + 1);
    }

    TEST_CASE("one grant across two levels raises both, with one LeveledUp each, stats and max HP at the new level")
    {
        Fixture f;
        f.registry.get<HealthComponent>(f.player)->currentHP = 15; // 4 damage taken (max 19 at level 5)
        CHECK(f.progression.grant(f.player, 300) == 300);         // 425: level 7 starts at 343, level 8 at 512
        CHECK(f.level() == 7);

        const auto gained = TestEvents::drain<ExperienceGained>(f.events);
        REQUIRE(gained.size() == 1);
        CHECK(gained[0].amount == 300);

        const Species &bulbasaur = *f.assets->find<Species>("bulbasaur");
        const CreatureStatValues at7 = CreatureStats::at(bulbasaur.base, 7);
        const auto *stats = f.registry.get<StatsComponent>(f.player);
        CHECK(stats->attack == at7.attack);
        CHECK(stats->defense == at7.defense);
        CHECK(stats->spAttack == at7.spAttack);
        CHECK(stats->spDefense == at7.spDefense);
        CHECK(stats->speed == at7.speed);
        const auto *hp = f.registry.get<HealthComponent>(f.player);
        CHECK(hp->maxHP == at7.maxHP);
        CHECK(hp->currentHP == at7.maxHP - 4);
    }

    TEST_CASE("LeveledUp follows ExperienceGained, once per level, in order")
    {
        Fixture f;
        std::vector<int> order; // 0 for exp, else the level
        Subscription a = f.events.subscribe<ExperienceGained>([&](const ExperienceGained &) { order.push_back(0); });
        Subscription b = f.events.subscribe<LeveledUp>([&](const LeveledUp &up) { order.push_back(up.level); });
        (void)f.progression.grant(f.player, 300);
        f.events.dispatch();
        CHECK(order == std::vector<int>{0, 6, 7});
    }

    TEST_CASE("exp stops at level 100")
    {
        Fixture f;
        const int cap = Experience::at(Growth::MediumFast, 100);
        CHECK(f.progression.grant(f.player, 2000000000) == cap - 125);
        CHECK(f.level() == 100);
        CHECK(f.exp() == cap);
        CHECK(f.progression.toNextLevel(f.player) == 0);
        CHECK(f.progression.grant(f.player, 10) == 0);
        f.events.dispatch();
        CHECK(TestEvents::drain<ExperienceGained>(f.events).empty());
    }

    TEST_CASE("toNextLevel is what the next level still needs, and granting it levels up exactly")
    {
        Fixture f;
        CHECK(f.progression.toNextLevel(f.player) == 216 - 125);
        (void)f.progression.grant(f.player, f.progression.toNextLevel(f.player));
        CHECK(f.level() == 6);
        CHECK(f.exp() == 216);
    }

    TEST_CASE("nothing happens for an amount below 1 or an entity without exp")
    {
        Fixture f;
        CHECK(f.progression.grant(f.player, 0) == 0);
        CHECK(f.progression.grant(f.player, -5) == 0);
        const EntityID plain = f.registry.create();
        CHECK(f.progression.grant(plain, 10) == 0);
        CHECK(f.progression.toNextLevel(plain) == 0);
        CHECK(TestEvents::drain<ExperienceGained>(f.events).empty());
    }

    TEST_CASE("a grant that reaches the evolution level marks the creature, and update shows it once")
    {
        Fixture f;
        const EntityID seed = f.creature("seed", 6); // evolves into sprout at 7 (mediumSlow)
        CHECK_FALSE(f.progression.isPending(seed));
        (void)f.progression.grant(seed, f.progression.toNextLevel(seed));
        REQUIRE(f.registry.get<CreatureComponent>(seed)->level == 7);
        CHECK(f.progression.isPending(seed));

        f.progression.update(false);
        REQUIRE(f.presenter.evolutions.size() == 1);
        CHECK(f.presenter.evolutions[0].entity == seed);
        CHECK(f.presenter.evolutions[0].from == f.assets->handle<Species>("seed"));
        CHECK(f.presenter.evolutions[0].into == f.assets->handle<Species>("sprout"));
        CHECK_FALSE(f.progression.isPending(seed));
        CHECK(f.progression.isEvolving());

        f.progression.update(false); // one evolution per mark
        CHECK(f.presenter.evolutions.size() == 1);
        REQUIRE(f.presenter.finishEvolution());
        CHECK_FALSE(f.progression.isEvolving());
        CHECK(f.registry.get<CreatureComponent>(seed)->species == f.assets->handle<Species>("sprout"));
        f.progression.update(false);
        CHECK(f.presenter.evolutions.size() == 1);
    }

    TEST_CASE("a pending evolution waits while the game is busy (a battle or a script)")
    {
        Fixture f;
        const EntityID seed = f.creature("seed", 6);
        (void)f.progression.grant(seed, f.progression.toNextLevel(seed));
        f.progression.update(true);
        f.progression.update(true);
        CHECK(f.presenter.evolutions.empty());
        CHECK(f.progression.isPending(seed));
        f.progression.update(false);
        CHECK(f.presenter.evolutions.size() == 1);
    }

    TEST_CASE("nothing is marked below the evolution level or without an evolution")
    {
        Fixture f;
        const EntityID seed = f.creature("seed", 5);
        (void)f.progression.grant(seed, f.progression.toNextLevel(seed)); // level 6, below 7
        CHECK_FALSE(f.progression.isPending(seed));
        const EntityID bloom = f.creature("bloom", 20); // the end of its chain
        (void)f.progression.grant(bloom, f.progression.toNextLevel(bloom));
        CHECK_FALSE(f.progression.isPending(bloom));
        CHECK_FALSE(f.progression.isPending(f.player)); // bulbasaur here has no evolution
        (void)f.progression.grant(f.player, f.progression.toNextLevel(f.player));
        CHECK_FALSE(f.progression.isPending(f.player));
        f.progression.update(false);
        CHECK(f.presenter.evolutions.empty());
    }

    TEST_CASE("a cancelled evolution comes back after the next grant, and a destroyed creature's mark is dropped")
    {
        Fixture f;
        const EntityID seed = f.creature("seed", 6);
        (void)f.progression.grant(seed, f.progression.toNextLevel(seed));
        f.progression.update(false);
        REQUIRE(f.presenter.finishEvolution(false)); // cancelled
        CHECK(f.registry.get<CreatureComponent>(seed)->species == f.assets->handle<Species>("seed"));
        f.progression.update(false);
        CHECK(f.presenter.evolutions.size() == 1); // no mark until the next grant

        (void)f.progression.grant(seed, 1);
        CHECK(f.progression.isPending(seed));
        f.registry.destroy(seed);
        f.progression.update(false);
        CHECK(f.presenter.evolutions.size() == 1);
        CHECK_FALSE(f.progression.isPending(seed));
    }
}

} // namespace pokemon_rpg
