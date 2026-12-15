// Tests for ProgressionService (game/domain/progression/ProgressionService.h,
// E05): exp from won wild battles, level ups with stats and max HP.
// Fixtures: tests/game/fixtures/creatures/ (bulbasaur and charmander, both
// mediumFast with baseExp 50).
#include <doctest/doctest.h>

#include <memory>
#include <vector>

#include "TestAssets.h"
#include "TestEvents.h"
#include "engine/assets/AssetDatabase.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/events/EventBus.h"
#include "game/content/metadata/Species.h"
#include "game/core/GameConfig.h"
#include "game/domain/health/HealthService.h"
#include "game/domain/progression/ProgressionService.h"
#include "game/ecs/battle/CreatureComponent.h"
#include "game/ecs/battle/CreatureStats.h"
#include "game/ecs/battle/Experience.h"
#include "game/ecs/battle/ExperienceComponent.h"
#include "game/ecs/battle/StatsComponent.h"
#include "game/ecs/health/HealthComponent.h"
#include "game/events/GameEvents.h"

namespace
{
    struct Fixture
    {
        GameConfig config;
        std::unique_ptr<AssetDatabase> assets = TestAssets::makeAssets({"creatures"});
        Registry registry;
        EventBus events;
        HealthService health{registry};
        ProgressionService progression{registry, health, *assets, events, config};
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

        BattleEnded won(int level = 5, bool wild = true, BattleOutcome outcome = BattleOutcome::Won) const
        {
            BattleEnded ended{player, EntityID{}, outcome};
            ended.opponentSpecies = assets->handle<Species>("charmander");
            ended.opponentLevel = level;
            ended.opponentWild = wild;
            return ended;
        }

        int exp() const { return registry.get<ExperienceComponent>(player)->exp; }
        int level() const { return registry.get<CreatureComponent>(player)->level; }
    };
}

TEST_SUITE("ProgressionService")
{
    TEST_CASE("a won battle against a wild Pokemon gives the player its yield")
    {
        Fixture f;
        CHECK(f.exp() == 125); // level 5 on mediumFast
        f.events.publish(f.won(5));
        const auto gained = TestEvents::drain<ExperienceGained>(f.events);
        REQUIRE(gained.size() == 1);
        CHECK(gained[0].entity == f.player);
        CHECK(gained[0].amount == 35); // 50 * 5 / 7
        CHECK(gained[0].position == Vec2f{64.f, 32.f});
        CHECK(f.exp() == 160);
        CHECK(f.level() == 5); // level 6 starts at 216
    }

    TEST_CASE("lost, fled and aborted battles, and a tame opponent, give nothing")
    {
        Fixture f;
        f.events.publish(f.won(5, true, BattleOutcome::Lost));
        f.events.publish(f.won(5, true, BattleOutcome::Fled));
        f.events.publish(f.won(5, true, BattleOutcome::Aborted));
        f.events.publish(f.won(5, false));
        BattleEnded noSpecies = f.won(5);
        noSpecies.opponentSpecies = {};
        f.events.publish(noSpecies);
        CHECK(TestEvents::drain<ExperienceGained>(f.events).empty());
        CHECK(f.exp() == 125);
    }

    TEST_CASE("experience.scale multiplies the yield, rounded down, at least 1")
    {
        Fixture f;
        f.config.experience.scale = 2.5f;
        f.events.publish(f.won(5)); // 35 * 2.5
        f.events.dispatch();
        CHECK(f.exp() == 125 + 87);

        f.config.experience.scale = 0.001f;
        f.events.publish(f.won(1));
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
}
