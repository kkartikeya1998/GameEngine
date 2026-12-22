// Tests for PartyService (pokemon_rpg/domain/party/PartyService.h, wild_pokemon WP07)
// and CreatureRecord (pokemon_rpg/ecs/battle/CreatureRecord.h): who is in the
// player's team and what the player's entity becomes. Fixtures: fixtures/creatures/
// (Bulbasaur, Charmander) and fixtures/evolving/ ("larva" evolves into "moth" at 7).
// The forms are recorded, not applied; GameSessionTests has the session's side.
#include <doctest/doctest.h>

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "TestAssets.h"
#include "TestEvents.h"
#include "TestPresenter.h"
#include "engine/assets/AssetDatabase.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/events/EventBus.h"
#include "pokemon_rpg/content/metadata/Species.h"
#include "pokemon_rpg/content/metadata/TypeInfo.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/domain/health/HealthService.h"
#include "pokemon_rpg/domain/party/PartyService.h"
#include "pokemon_rpg/domain/progression/EvolutionService.h"
#include "pokemon_rpg/domain/progression/ProgressionService.h"
#include "pokemon_rpg/ecs/actor/ActionComponent.h"
#include "pokemon_rpg/ecs/battle/CreatureRecord.h"
#include "pokemon_rpg/ecs/battle/CreatureStats.h"
#include "pokemon_rpg/ecs/battle/Experience.h"
#include "pokemon_rpg/ecs/inventory/InventoryComponent.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"
#include "pokemon_rpg/events/PartyEvents.h"

namespace pokemon_rpg
{
using engine::AssetDatabase;
using engine::AssetHandle;
using engine::EntityID;
using engine::EventBus;
using engine::PositionComponent;
using engine::Registry;

namespace
{
    using Forms = std::vector<std::pair<EntityID, std::string>>;

    struct Fixture
    {
        GameConfig config;
        std::unique_ptr<AssetDatabase> assets = TestAssets::makeAssets({"creatures", "evolving"});
        Registry registry;
        EventBus events;
        HealthService health{registry};
        TestPresenter presenter;
        Forms forms; // every form applied by the party, in order
        EvolutionService evolution{registry, health, *assets, events, [](EntityID, const std::string &) {}};
        ProgressionService progression{registry, health, evolution, presenter, *assets, events, config};
        PartyService party{registry, health, progression, *assets, events,
                           [this](EntityID entity, const std::string &species) { forms.emplace_back(entity, species); }};
        EntityID player = registry.create();

        explicit Fixture(const char *species = "bulbasaur", int level = 5)
        {
            registry.add<PositionComponent>(player, 64.f, 32.f);
            registry.add<InventoryComponent>(player);
            registry.add<ElevationComponent>(player);
            registry.add<ActionComponent>(player);
            record(species, level).putOn(registry, player);
        }

        AssetHandle<Species> species(const char *id) const { return assets->handle<Species>(id); }

        CreatureRecord record(const char *id, int level) const
        {
            return CreatureRecord::make(*assets, species(id), level);
        }

        AssetHandle<Species> leader() const { return registry.get<CreatureComponent>(player)->species; }

        // The species of those who wait, in their order.
        std::vector<std::string> waiting() const
        {
            std::vector<std::string> ids;
            for (const CreatureRecord &other : party.others(player))
                ids.push_back(assets->idOf(other.creature.species));
            return ids;
        }
    };

    using Ids = std::vector<std::string>;
}

TEST_SUITE("CreatureRecord")
{
    TEST_CASE("make gives one at the start of its level, healthy, with its species' stats, types and moves")
    {
        const Fixture f;
        const CreatureRecord record = f.record("charmander", 9);
        const Species &species = f.assets->get(f.species("charmander"));
        const CreatureStatValues stats = CreatureStats::at(species.base, 9);
        CHECK(record.creature.species == f.species("charmander"));
        CHECK(record.creature.level == 9);
        CHECK(record.experience.exp == Experience::at(species.growth, 9));
        CHECK(record.stats.attack == stats.attack);
        CHECK(record.stats.speed == stats.speed);
        CHECK(record.stats.types[0] == f.assets->handle<TypeInfo>("fire"));
        CHECK(record.stats.types[1] == f.assets->handle<TypeInfo>("normal"));
        CHECK(record.health.currentHP == stats.maxHP);
        CHECK(record.health.maxHP == stats.maxHP);
        REQUIRE(record.moves.count == 2);
        CHECK(record.moves.slots[0] == f.assets->handle<MoveMetadata>("tackle"));
        CHECK(record.moves.slots[1] == f.assets->handle<MoveMetadata>("ember"));
        CHECK(record.moves.lastUsed == 0);
    }

    TEST_CASE("of reads back what putOn wrote, and nothing from who isn't a whole creature")
    {
        Fixture f;
        CreatureRecord record = f.record("charmander", 9);
        record.health.currentHP = 3;
        record.experience.exp += 7;
        record.moves.lastUsed = 1;
        const EntityID id = f.registry.create();
        CHECK_FALSE(CreatureRecord::of(f.registry, id).has_value());
        record.putOn(f.registry, id);
        const std::optional<CreatureRecord> read = CreatureRecord::of(f.registry, id);
        REQUIRE(read.has_value());
        CHECK(read->creature.species == f.species("charmander"));
        CHECK(read->creature.level == 9);
        CHECK(read->experience.exp == record.experience.exp);
        CHECK(read->health.currentHP == 3);
        CHECK(read->moves.count == 2);
        CHECK(read->moves.lastUsed == 1);

        f.registry.remove<StatsComponent>(id);
        CHECK_FALSE(CreatureRecord::of(f.registry, id).has_value());
    }
}

TEST_SUITE("PartyService")
{
    TEST_CASE("a player alone is a team of one - others join behind each other, up to six with the leader")
    {
        Fixture f;
        CHECK(f.party.size(f.player) == 1);
        CHECK(f.party.others(f.player).empty());
        CHECK_FALSE(f.party.isFull(f.player));

        for (const char *id : {"charmander", "larva", "moth", "bulbasaur", "larva"})
        {
            CHECK_FALSE(f.party.isFull(f.player));
            CHECK(f.party.add(f.player, f.record(id, 4)));
        }
        CHECK(f.party.size(f.player) == PartyService::kMaxSize);
        CHECK(f.party.isFull(f.player));
        CHECK(f.waiting() == Ids{"charmander", "larva", "moth", "bulbasaur", "larva"});
        CHECK(f.leader() == f.species("bulbasaur")); // whoever joins, the leader stays
        CHECK(f.forms.empty());

        const auto joined = TestEvents::drain<PartyChanged>(f.events);
        REQUIRE(joined.size() == 5);
        CHECK(joined[0].player == f.player);
        CHECK(joined[0].change == PartyChange::Joined);
        CHECK(joined[0].species == f.species("charmander"));

        CHECK_FALSE(f.party.add(f.player, f.record("moth", 4)));
        CHECK(f.party.size(f.player) == 6);
        CHECK(TestEvents::drain<PartyChanged>(f.events).empty());
    }

    TEST_CASE("nobody joins who isn't a Pokemon, or a player who isn't one")
    {
        Fixture f;
        CHECK_FALSE(f.party.add(f.player, CreatureRecord{}));
        CHECK_FALSE(f.party.add(f.registry.create(), f.record("moth", 4)));
        CHECK_FALSE(f.party.add(EntityID{}, f.record("moth", 4)));
        CHECK(f.party.size(f.player) == 1);
        CHECK(TestEvents::drain<PartyChanged>(f.events).empty());
    }

    TEST_CASE("lead makes the player's entity the other Pokemon, and the old one waits in its place as it was")
    {
        Fixture f;
        REQUIRE(f.party.add(f.player, f.record("larva", 3)));
        CreatureRecord hurt = f.record("charmander", 9);
        hurt.health.currentHP = 4;
        hurt.experience.exp += 5;
        hurt.moves.lastUsed = 1;
        REQUIRE(f.party.add(f.player, hurt));
        REQUIRE(f.party.add(f.player, f.record("moth", 3)));
        f.registry.get<HealthComponent>(f.player)->currentHP = 11;
        f.registry.get<InventoryComponent>(f.player)->items.push_back({"potion", 2});
        (void)TestEvents::drain<PartyChanged>(f.events);

        REQUIRE(f.party.lead(f.player, 1));
        CHECK(f.leader() == f.species("charmander"));
        CHECK(f.registry.get<CreatureComponent>(f.player)->level == 9);
        CHECK(f.registry.get<ExperienceComponent>(f.player)->exp == hurt.experience.exp);
        CHECK(f.registry.get<HealthComponent>(f.player)->currentHP == 4);
        CHECK(f.registry.get<HealthComponent>(f.player)->maxHP == hurt.health.maxHP);
        CHECK(f.registry.get<StatsComponent>(f.player)->attack == hurt.stats.attack);
        CHECK(f.registry.get<StatsComponent>(f.player)->types[0] == f.assets->handle<TypeInfo>("fire"));
        CHECK(f.registry.get<MovesetComponent>(f.player)->count == 2);
        CHECK(f.registry.get<MovesetComponent>(f.player)->lastUsed == 1);
        CHECK(f.forms == Forms{{f.player, "charmander"}});
        // What isn't the Pokemon's stays the player's.
        CHECK(f.registry.get<InventoryComponent>(f.player)->items.size() == 1);
        CHECK(f.registry.get<PositionComponent>(f.player)->x == 64.f);

        CHECK(f.waiting() == Ids{"larva", "bulbasaur", "moth"});
        const CreatureRecord &old = f.party.others(f.player)[1];
        CHECK(old.creature.level == 5);
        CHECK(old.health.currentHP == 11);
        CHECK(old.moves.count == 1);

        const auto changed = TestEvents::drain<PartyChanged>(f.events);
        REQUIRE(changed.size() == 1);
        CHECK(changed[0].change == PartyChange::Leads);
        CHECK(changed[0].species == f.species("charmander"));

        REQUIRE(f.party.lead(f.player, 1)); // and back
        CHECK(f.leader() == f.species("bulbasaur"));
        CHECK(f.registry.get<HealthComponent>(f.player)->currentHP == 11);
        CHECK(f.waiting() == Ids{"larva", "charmander", "moth"});
        CHECK(f.party.others(f.player)[1].health.currentHP == 4);
    }

    TEST_CASE("lead changes nothing for a place nobody has, in a jump, or for one that is hurt")
    {
        Fixture f;
        CHECK_FALSE(f.party.lead(f.player, 0)); // alone
        REQUIRE(f.party.add(f.player, f.record("moth", 3)));
        (void)TestEvents::drain<PartyChanged>(f.events);
        CHECK_FALSE(f.party.lead(f.player, 1));

        f.registry.get<ElevationComponent>(f.player)->mode = Airborne{0.f, 100.f, 0.f};
        CHECK_FALSE(f.party.lead(f.player, 0));
        f.registry.get<ElevationComponent>(f.player)->mode = Grounded{};
        f.registry.get<ActionComponent>(f.player)->state = Hurt{0.1f};
        CHECK_FALSE(f.party.lead(f.player, 0));
        CHECK(f.leader() == f.species("bulbasaur"));
        CHECK(f.waiting() == Ids{"moth"});
        CHECK(f.forms.empty());
        CHECK(TestEvents::drain<PartyChanged>(f.events).empty());

        f.registry.get<ActionComponent>(f.player)->state = Ready{};
        CHECK(f.party.lead(f.player, 0));
    }

    TEST_CASE("an evolution that waits stays with its Pokemon: not for the next leader, and asked for when it leads again")
    {
        Fixture f("larva", 6);
        REQUIRE(f.party.add(f.player, f.record("bulbasaur", 5)));
        (void)f.progression.grant(f.player, f.progression.toNextLevel(f.player));
        REQUIRE(f.progression.isPending(f.player));

        REQUIRE(f.party.lead(f.player, 0));
        CHECK_FALSE(f.progression.isPending(f.player));
        f.progression.update(false);
        CHECK(f.presenter.evolutions.empty());

        REQUIRE(f.party.lead(f.player, 0));
        CHECK(f.progression.isPending(f.player));
        f.progression.update(false);
        REQUIRE(f.presenter.openEvolutions() == 1);

        CHECK_FALSE(f.party.lead(f.player, 0)); // it plays
        CHECK(f.leader() == f.species("larva"));
        REQUIRE(f.presenter.finishEvolution());
        CHECK(f.leader() == f.species("moth"));
        REQUIRE(f.party.lead(f.player, 0));
        CHECK(f.waiting() == Ids{"moth"}); // as it evolved
    }

    TEST_CASE("lead says why it can't be done (WP11)")
    {
        Fixture f;
        const auto why = [&f](std::size_t index)
        {
            const auto led = f.party.lead(f.player, index);
            REQUIRE_FALSE(led.ok());
            return led.error();
        };
        CHECK(why(0) == LeadError::NobodyThere);
        REQUIRE(f.party.add(f.player, f.record("moth", 3)));
        f.registry.get<ElevationComponent>(f.player)->mode = Airborne{0.f, 100.f, 0.f};
        CHECK(why(0) == LeadError::Airborne);
        f.registry.get<ElevationComponent>(f.player)->mode = Grounded{};
        f.registry.get<ActionComponent>(f.player)->state = Hurt{0.1f};
        CHECK(why(0) == LeadError::Hurt);
        f.registry.get<ActionComponent>(f.player)->state = UsingMove{};
        CHECK(why(0) == LeadError::UsingMove);
    }

    TEST_CASE("move gives one that waits another place, and those between move up or down (WP11)")
    {
        Fixture f;
        for (const char *id : {"charmander", "larva", "moth", "bulbasaur"})
            REQUIRE(f.party.add(f.player, f.record(id, 4)));
        (void)TestEvents::drain<PartyChanged>(f.events);

        REQUIRE(f.party.move(f.player, 0, 2));
        CHECK(f.waiting() == Ids{"larva", "moth", "charmander", "bulbasaur"});
        const auto moved = TestEvents::drain<PartyChanged>(f.events);
        REQUIRE(moved.size() == 1);
        CHECK(moved[0].change == PartyChange::Moved);
        CHECK(moved[0].species == f.species("charmander"));
        REQUIRE(f.party.move(f.player, 3, 0));
        CHECK(f.waiting() == Ids{"bulbasaur", "larva", "moth", "charmander"});
        CHECK(f.leader() == f.species("bulbasaur"));
        CHECK(f.forms.empty());

        (void)TestEvents::drain<PartyChanged>(f.events);
        CHECK_FALSE(f.party.move(f.player, 1, 1));
        CHECK_FALSE(f.party.move(f.player, 0, 4));
        CHECK_FALSE(f.party.move(f.player, 4, 0));
        CHECK_FALSE(f.party.move(EntityID{}, 0, 1));
        CHECK(TestEvents::drain<PartyChanged>(f.events).empty());
    }

    TEST_CASE("release lets one that waits go - the others move up, and there is room again")
    {
        Fixture f;
        for (const char *id : {"charmander", "larva", "moth", "larva", "larva"})
            REQUIRE(f.party.add(f.player, f.record(id, 4)));
        (void)TestEvents::drain<PartyChanged>(f.events);

        CHECK_FALSE(f.party.release(f.player, 5));
        REQUIRE(f.party.release(f.player, 1));
        CHECK(f.waiting() == Ids{"charmander", "moth", "larva", "larva"});
        CHECK_FALSE(f.party.isFull(f.player));
        const auto changed = TestEvents::drain<PartyChanged>(f.events);
        REQUIRE(changed.size() == 1);
        CHECK(changed[0].change == PartyChange::Released);
        CHECK(changed[0].species == f.species("larva"));
        CHECK(f.leader() == f.species("bulbasaur"));

        while (!f.party.others(f.player).empty())
            REQUIRE(f.party.release(f.player, 0));
        CHECK_FALSE(f.party.release(f.player, 0)); // the leader stays
        CHECK(f.party.size(f.player) == 1);
    }

    TEST_CASE("sendOut takes the first with HP left, backInOrder restores the team, and between them nobody else changes it (D231)")
    {
        Fixture f;
        CreatureRecord fainted = f.record("larva", 4);
        fainted.health.currentHP = 0;
        REQUIRE(f.party.add(f.player, fainted));
        REQUIRE(f.party.add(f.player, f.record("charmander", 6)));
        REQUIRE(f.party.add(f.player, f.record("moth", 9)));
        CHECK(f.party.ableToFight(f.player) == 3);
        CHECK(f.party.canSendOut(f.player));
        CHECK_FALSE(f.party.isAnotherOut());

        f.registry.get<HealthComponent>(f.player)->currentHP = 0;
        CHECK(f.party.sendOut(f.player) == f.species("charmander"));
        CHECK(f.party.isAnotherOut());
        CHECK(f.waiting() == Ids{"larva", "bulbasaur", "moth"});
        CHECK(f.party.ableToFight(f.player) == 2);
        CHECK(f.party.lead(f.player, 2).error() == LeadError::InBattle);
        CHECK_FALSE(f.party.move(f.player, 0, 1));
        CHECK_FALSE(f.party.release(f.player, 0));

        f.registry.get<HealthComponent>(f.player)->currentHP = 0;
        CHECK(f.party.sendOut(f.player) == f.species("moth"));
        CHECK_FALSE(f.party.canSendOut(f.player));
        CHECK_FALSE(f.party.sendOut(f.player).has_value());
        CHECK(f.leader() == f.species("moth"));

        f.party.recover(f.player, false);
        CHECK(f.party.ableToFight(f.player) == 4);
        f.forms.clear();
        f.party.backInOrder(f.player);
        CHECK(f.leader() == f.species("bulbasaur"));
        CHECK(f.waiting() == Ids{"larva", "charmander", "moth"});
        CHECK(f.forms == Forms{{f.player, "bulbasaur"}}); // its look changes once
        CHECK(f.registry.get<HealthComponent>(f.player)->currentHP == 1);
        CHECK_FALSE(f.party.isAnotherOut());
        f.party.backInOrder(f.player); // nothing more
        CHECK(f.leader() == f.species("bulbasaur"));
        CHECK(f.party.release(f.player, 0));
    }

    TEST_CASE("switchTo counts the places of before the battle, whoever is out (D233)")
    {
        Fixture f; // a Bulbasaur leads
        CreatureRecord fainted = f.record("larva", 4);
        fainted.health.currentHP = 0;
        REQUIRE(f.party.add(f.player, f.record("charmander", 6)));
        REQUIRE(f.party.add(f.player, f.record("moth", 9)));
        REQUIRE(f.party.add(f.player, fainted));

        CHECK_FALSE(f.party.switchTo(f.player, 0).has_value()); // out already
        CHECK_FALSE(f.party.switchTo(f.player, 3).has_value()); // no HP
        CHECK_FALSE(f.party.switchTo(f.player, 4).has_value()); // nobody there
        CHECK_FALSE(f.party.isAnotherOut());

        CHECK(f.party.switchTo(f.player, 1) == f.species("charmander"));
        CHECK(f.party.switchTo(f.player, 2) == f.species("moth"));
        CHECK_FALSE(f.party.switchTo(f.player, 2).has_value());
        CHECK(f.party.switchTo(f.player, 1) == f.species("charmander"));
        CHECK(f.party.switchTo(f.player, 0) == f.species("bulbasaur"));
        CHECK(f.party.switchTo(f.player, 2) == f.species("moth"));
        REQUIRE(f.party.isAnotherOut());

        f.party.backInOrder(f.player);
        CHECK(f.leader() == f.species("bulbasaur"));
        CHECK(f.waiting() == Ids{"charmander", "moth", "larva"});
        CHECK_FALSE(f.party.isAnotherOut());
    }

    TEST_CASE("alone nobody can be sent out")
    {
        Fixture f;
        CHECK_FALSE(f.party.canSendOut(f.player));
        CHECK_FALSE(f.party.sendOut(f.player).has_value());
        CHECK_FALSE(f.party.switchTo(f.player, 0).has_value());
        CHECK_FALSE(f.party.switchTo(f.player, 1).has_value());
        CHECK(f.party.ableToFight(f.player) == 1);
        CHECK(f.party.ableToFight(EntityID{}) == 0);
    }
}

} // namespace pokemon_rpg
