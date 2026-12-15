// Tests for BattleDirector (game/domain/battle/BattleDirector.h), driven
// directly: start and its refusals, the combatant components, the outcomes of
// update (D54, D56 Q2), onDone once, and MapLoaded aborting without a
// callback. Until damage exists (B08), a test ends a battle by setting a
// side's HealthComponent to 0 through the registry.
#include <doctest/doctest.h>

#include <memory>
#include <vector>

#include "TestEvents.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/VelocityComponent.h"
#include "engine/events/EventBus.h"
#include "game/core/GameConfig.h"
#include "game/domain/battle/BattleDirector.h"
#include "game/ecs/battle/BattleAIComponent.h"
#include "game/ecs/battle/CombatantComponent.h"
#include "game/ecs/battle/CreatureComponent.h"
#include "game/ecs/battle/HealthBarComponent.h"
#include "game/ecs/battle/WildComponent.h"
#include "game/ecs/health/HealthComponent.h"
#include "game/ecs/movement/MovementStateComponent.h"
#include "game/events/GameEvents.h"

namespace
{
    constexpr float kTile = 64.f;
    constexpr float kStep = 1.f / 60.f;

    GameConfig config()
    {
        GameConfig c;
        c.tileSize = kTile;
        return c; // battle.fleeDistance: 6 tiles
    }

    struct Fixture
    {
        GameConfig cfg = config();
        Registry registry;
        EventBus events;
        std::unique_ptr<BattleDirector> director = std::make_unique<BattleDirector>(registry, events, cfg);
        EntityID player = creature(0.f, 0.f, 24);
        EntityID wild = creature(2 * kTile, 0.f, 19);
        std::vector<BattleOutcome> outcomes; // every onDone call, in order

        Fixture() { registry.add<WildComponent>(wild); }

        EntityID creature(float x, float y, int hp)
        {
            EntityID id = registry.create();
            registry.add<PositionComponent>(id, x, y);
            registry.add<VelocityComponent>(id, 3.f, 4.f);
            registry.add<MovementStateComponent>(id).current = MovementState::Walking;
            registry.add<CreatureComponent>(id);
            registry.add<HealthComponent>(id, hp, hp);
            return id;
        }

        BattleDirector::DoneFn record()
        {
            return [this](BattleOutcome outcome) { outcomes.push_back(outcome); };
        }

        Result<void, BattleError> start(EntityID opponent) { return director->start({player, opponent}, record()); }

        void startWild() { REQUIRE(start(wild).ok()); }

        void setHP(EntityID id, int hp) { registry.get<HealthComponent>(id)->currentHP = hp; }

        bool isCombatant(EntityID id) const
        {
            return registry.has<CombatantComponent>(id) || registry.has<HealthBarComponent>(id) ||
                   registry.has<BattleAIComponent>(id);
        }
    };
}

TEST_SUITE("BattleDirector")
{
    TEST_CASE("start makes both sides combatants, stops them and publishes BattleStarted")
    {
        Fixture f;
        f.startWild();
        CHECK(f.director->isRunning());

        REQUIRE(f.registry.has<CombatantComponent>(f.player));
        REQUIRE(f.registry.has<CombatantComponent>(f.wild));
        CHECK(f.registry.get<CombatantComponent>(f.player)->side == BattleSide::Player);
        CHECK(f.registry.get<CombatantComponent>(f.wild)->side == BattleSide::Opponent);
        CHECK(f.registry.get<CombatantComponent>(f.player)->cooldown == 0.f);
        CHECK(f.registry.has<HealthBarComponent>(f.player));
        CHECK(f.registry.get<HealthBarComponent>(f.wild)->shown == 1.f); // starts full
        CHECK(f.registry.has<BattleAIComponent>(f.wild));
        CHECK_FALSE(f.registry.has<BattleAIComponent>(f.player));
        for (EntityID id : {f.player, f.wild})
        {
            CHECK(f.registry.get<VelocityComponent>(id)->vx == 0.f);
            CHECK(f.registry.get<VelocityComponent>(id)->vy == 0.f);
            CHECK(f.registry.get<MovementStateComponent>(id)->current == MovementState::Idle);
        }

        const auto started = TestEvents::drain<BattleStarted>(f.events);
        REQUIRE(started.size() == 1);
        CHECK(started[0].player == f.player);
        CHECK(started[0].opponent == f.wild);
        CHECK(f.outcomes.empty());
    }

    TEST_CASE("start refuses what can't battle, and changes nothing")
    {
        Fixture f;
        EntityID rock = f.registry.create(); // not a creature
        f.registry.add<HealthComponent>(rock, 5, 5);
        EntityID ghost = f.registry.create(); // a creature without health
        f.registry.add<CreatureComponent>(ghost);
        EntityID fainted = f.creature(kTile, 0.f, 10);
        f.setHP(fainted, 0);
        EntityID gone = f.creature(kTile, 0.f, 10);
        f.registry.destroy(gone);

        auto refused = [&](EntityID opponent, BattleError expected)
        {
            const Result<void, BattleError> result = f.start(opponent);
            REQUIRE_FALSE(result.ok());
            CHECK(result.error() == expected);
        };
        refused(rock, BattleError::NotACreature);
        refused(ghost, BattleError::NoHealth);
        refused(fainted, BattleError::Dead);
        refused(gone, BattleError::Dead);
        refused(f.player, BattleError::SameEntity); // an item's script targets its user

        f.setHP(f.player, 0);
        refused(f.wild, BattleError::Dead); // the player's side is checked too

        CHECK_FALSE(f.director->isRunning());
        CHECK(f.registry.collect<CombatantComponent>().empty());
        CHECK(f.registry.get<VelocityComponent>(f.wild)->vx == 3.f);
        CHECK(TestEvents::drain<BattleStarted>(f.events).empty());
        CHECK(f.outcomes.empty());
    }

    TEST_CASE("start refuses while a battle runs, and the running one goes on")
    {
        Fixture f;
        f.startWild();
        EntityID other = f.creature(kTile, kTile, 10);

        const Result<void, BattleError> second = f.start(other);
        REQUIRE_FALSE(second.ok());
        CHECK(second.error() == BattleError::AlreadyRunning);
        CHECK_FALSE(f.isCombatant(other));
        CHECK(f.registry.has<CombatantComponent>(f.wild));
        CHECK(TestEvents::drain<BattleStarted>(f.events).size() == 1);
    }

    TEST_CASE("the battle goes on while both sides have HP and the player is near")
    {
        Fixture f;
        f.startWild();
        for (int i = 0; i < 120; ++i)
            f.director->update(kStep);
        CHECK(f.director->isRunning());
        CHECK(f.outcomes.empty());
        CHECK(f.registry.alive(f.wild));
    }

    TEST_CASE("the opponent at 0 HP: Won, a wild opponent is destroyed, BattleEnded, onDone once")
    {
        Fixture f;
        f.startWild();
        f.setHP(f.wild, 0);
        CHECK(f.director->isRunning()); // decided in update, not when HP changes

        f.director->update(kStep);
        CHECK_FALSE(f.director->isRunning());
        CHECK_FALSE(f.registry.alive(f.wild));
        CHECK_FALSE(f.isCombatant(f.player));
        CHECK(f.outcomes == std::vector<BattleOutcome>{BattleOutcome::Won});

        const auto ended = TestEvents::drain<BattleEnded>(f.events);
        REQUIRE(ended.size() == 1);
        CHECK(ended[0].player == f.player);
        CHECK(ended[0].opponent == f.wild);
        CHECK(ended[0].outcome == BattleOutcome::Won);

        f.director->update(kStep); // nothing runs any more
        CHECK(f.outcomes.size() == 1);
    }

    TEST_CASE("a non-wild opponent at 0 HP is kept, without its combatant components")
    {
        Fixture f;
        EntityID tame = f.creature(kTile, 0.f, 12);
        REQUIRE(f.start(tame).ok());
        f.setHP(tame, 0);
        f.director->update(kStep);

        CHECK(f.outcomes == std::vector<BattleOutcome>{BattleOutcome::Won});
        REQUIRE(f.registry.alive(tame));
        CHECK_FALSE(f.isCombatant(tame));
        CHECK(f.registry.get<HealthComponent>(tame)->currentHP == 0);
    }

    TEST_CASE("the player at 0 HP: Lost, and the player's HP is back to max where they stand")
    {
        Fixture f;
        f.startWild();
        f.registry.get<PositionComponent>(f.player)->x = 3 * kTile;
        f.setHP(f.player, 0);
        f.director->update(kStep);

        CHECK(f.outcomes == std::vector<BattleOutcome>{BattleOutcome::Lost});
        CHECK(f.registry.get<HealthComponent>(f.player)->currentHP == 24);
        CHECK(f.registry.get<PositionComponent>(f.player)->x == 3 * kTile);
        REQUIRE(f.registry.alive(f.wild)); // the opponent stays, out of the battle
        CHECK_FALSE(f.isCombatant(f.wild));
        CHECK_FALSE(f.isCombatant(f.player));
        const auto ended = TestEvents::drain<BattleEnded>(f.events);
        REQUIRE(ended.size() == 1);
        CHECK(ended[0].outcome == BattleOutcome::Lost);
    }

    TEST_CASE("both sides at 0 HP in one step: the player wins")
    {
        Fixture f;
        f.startWild();
        f.setHP(f.wild, 0);
        f.setHP(f.player, 0);
        f.director->update(kStep);
        CHECK(f.outcomes == std::vector<BattleOutcome>{BattleOutcome::Won});
    }

    TEST_CASE("the player farther than the flee distance (6 tiles): Fled; at the distance the battle goes on")
    {
        Fixture f;
        f.startWild(); // the wild one stands at (2, 0) tiles
        auto &pos = *f.registry.get<PositionComponent>(f.player);
        pos.x = 8 * kTile; // exactly 6 tiles
        f.director->update(kStep);
        CHECK(f.director->isRunning());

        pos.x = -2.f * kTile;
        pos.y = 4.5f * kTile; // dx 4, dy 4.5: 6.02 tiles, diagonally
        f.director->update(kStep);
        CHECK_FALSE(f.director->isRunning());
        CHECK(f.outcomes == std::vector<BattleOutcome>{BattleOutcome::Fled});
        CHECK(f.registry.alive(f.wild)); // a wild opponent that was fled from stays
        CHECK(f.registry.get<HealthComponent>(f.wild)->currentHP == 19);
        CHECK_FALSE(f.isCombatant(f.wild));
    }

    TEST_CASE("the flee distance comes from GameConfig")
    {
        Fixture f;
        f.cfg.battle.fleeDistance = 1.f; // the director reads the config it was given, each step
        f.startWild();                  // 2 tiles apart
        f.director->update(kStep);
        CHECK(f.outcomes == std::vector<BattleOutcome>{BattleOutcome::Fled});
    }

    TEST_CASE("cooldowns count down by the step time, to 0")
    {
        Fixture f;
        f.startWild();
        f.registry.get<CombatantComponent>(f.player)->cooldown = 0.5f;
        f.registry.get<CombatantComponent>(f.wild)->cooldown = 0.1f;

        f.director->update(0.25f);
        CHECK(f.registry.get<CombatantComponent>(f.player)->cooldown == doctest::Approx(0.25f));
        CHECK(f.registry.get<CombatantComponent>(f.wild)->cooldown == 0.f);
    }

    TEST_CASE("MapLoaded aborts the battle: BattleEnded Aborted, and onDone is never called")
    {
        Fixture f;
        f.startWild();
        (void)TestEvents::drain<BattleStarted>(f.events);

        f.registry.clear(); // what the map load did before publishing MapLoaded
        f.events.publish(MapLoaded{"second", EntityID{}, EntityID{}});
        const auto ended = TestEvents::drain<BattleEnded>(f.events); // MapLoaded, then its BattleEnded
        CHECK_FALSE(f.director->isRunning());
        REQUIRE(ended.size() == 1);
        CHECK(ended[0].outcome == BattleOutcome::Aborted);

        f.director->update(kStep);
        CHECK(f.outcomes.empty());

        f.player = f.creature(0.f, 0.f, 24); // the new map's player
        f.wild = f.creature(kTile, 0.f, 19);
        f.startWild(); // a new battle can start
        f.setHP(f.wild, 0);
        f.director->update(kStep);
        CHECK(f.outcomes == std::vector<BattleOutcome>{BattleOutcome::Won}); // the new battle's only
    }

    TEST_CASE("MapLoaded without a battle does nothing")
    {
        Fixture f;
        f.events.publish(MapLoaded{"second", EntityID{}, EntityID{}});
        CHECK(TestEvents::drain<BattleEnded>(f.events).empty());
    }

    TEST_CASE("a side destroyed by other code ends the battle as Aborted, and onDone is called")
    {
        Fixture f;
        f.startWild();
        f.registry.destroy(f.wild);
        f.director->update(kStep);

        CHECK_FALSE(f.director->isRunning());
        CHECK(f.outcomes == std::vector<BattleOutcome>{BattleOutcome::Aborted});
        CHECK_FALSE(f.isCombatant(f.player));
    }

    TEST_CASE("onDone may start the next battle")
    {
        Fixture f;
        EntityID next = f.creature(kTile, kTile, 10);
        bool restarted = false;
        REQUIRE(f.director
                    ->start({f.player, f.wild},
                            [&](BattleOutcome)
                            {
                                restarted = f.director->start({f.player, next}, f.record()).ok();
                            })
                    .ok());
        f.setHP(f.wild, 0);
        f.director->update(kStep);

        CHECK(restarted);
        CHECK(f.director->isRunning());
        CHECK(f.registry.has<CombatantComponent>(f.player)); // the second battle's, kept by the first's end
        CHECK(f.registry.has<BattleAIComponent>(next));

        f.setHP(next, 0);
        f.director->update(kStep);
        CHECK(f.outcomes == std::vector<BattleOutcome>{BattleOutcome::Won});
    }

    TEST_CASE("it subscribes to MapLoaded on construction and unsubscribes when destroyed")
    {
        Fixture f;
        CHECK(f.events.subscriberCount<MapLoaded>() == 1);
        f.startWild();
        f.director.reset(); // the session ends mid-battle
        CHECK(f.events.subscriberCount<MapLoaded>() == 0);
        CHECK(f.outcomes.empty());
    }
}
