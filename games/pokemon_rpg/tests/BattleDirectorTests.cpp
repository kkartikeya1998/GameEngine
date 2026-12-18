// Tests for BattleDirector (pokemon_rpg/domain/battle/BattleDirector.h), driven
// directly: start and its refusals, the combatant components, the outcomes of
// update (D54, D56 Q2), onDone once, MapLoaded aborting without a callback,
// and resolveHits (B08, D51): damage by the formula, the facts it publishes
// and the hits it ignores. Several opponents (group_battle G02): the roster,
// the reserve, joining after a faint, and the end. Outside resolveHits a test
// ends a battle by setting a side's HealthComponent to 0. Species, types and
// moves come from fixtures/creatures/.
#include <doctest/doctest.h>

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "TestAssets.h"
#include "TestEvents.h"
#include "engine/assets/AssetDatabase.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/VelocityComponent.h"
#include "engine/events/EventBus.h"
#include "engine/utility/Random.h"
#include "pokemon_rpg/content/metadata/MoveMetadata.h"
#include "pokemon_rpg/content/metadata/MoveMotions.h"
#include "pokemon_rpg/content/metadata/Species.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/domain/battle/BattleDirector.h"
#include "pokemon_rpg/domain/battle/DamageCalc.h"
#include "pokemon_rpg/domain/battle/MoveRunner.h"
#include "pokemon_rpg/domain/health/HealthService.h"
#include "pokemon_rpg/ecs/actor/ActionComponent.h"
#include "pokemon_rpg/ecs/actor/ActorAction.h"
#include "pokemon_rpg/ecs/actor/ActorIntentComponent.h"
#include "pokemon_rpg/ecs/battle/BattleAIComponent.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"
#include "pokemon_rpg/ecs/battle/CreatureComponent.h"
#include "pokemon_rpg/ecs/battle/HealthBarComponent.h"
#include "pokemon_rpg/ecs/battle/DashState.h"
#include "pokemon_rpg/ecs/battle/MoveHit.h"
#include "pokemon_rpg/ecs/battle/MoveMotionSystem.h"
#include "pokemon_rpg/ecs/battle/MovesetComponent.h"
#include "pokemon_rpg/ecs/battle/ReserveComponent.h"
#include "pokemon_rpg/ecs/battle/StatsComponent.h"
#include "pokemon_rpg/ecs/battle/WildComponent.h"
#include "pokemon_rpg/ecs/health/HealthComponent.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"
#include "pokemon_rpg/ecs/movement/MovementStateComponent.h"
#include "pokemon_rpg/ecs/npc/SwarmComponent.h"
#include "pokemon_rpg/events/BattleEvents.h"
#include "pokemon_rpg/events/WorldEvents.h"
#include "pokemon_rpg/world/INavigationQuery.h"
#include "pokemon_rpg/world/SpatialIndex.h"

namespace pokemon_rpg
{
using engine::AABB;
using engine::AssetDatabase;
using engine::CollisionComponent;
using engine::EntityID;
using engine::EventBus;
using engine::PositionComponent;
using engine::Random;
using engine::Registry;
using engine::Result;
using engine::Subscription;
using engine::Vec2f;
using engine::VelocityComponent;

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

    // `id`'s dash, or nullptr when it isn't dashing.
    const DashState *dashOf(const Registry &registry, EntityID id)
    {
        return ActorAction::motion<DashState>(registry.get<ActionComponent>(id));
    }
    bool dashing(const Registry &registry, EntityID id) { return dashOf(registry, id) != nullptr; }

    // Nothing blocks anywhere.
    struct OpenNavigation final : INavigationQuery
    {
        bool inBounds(const AABB &) const override { return true; }
        bool isPassable(const AABB &, Traversal) const override { return true; }
        bool isBlocked(const Volume &, EntityID) const override { return false; }
        Floor floorUnder(const Volume &, EntityID) const override { return {}; }
    };

    struct Fixture
    {
        GameConfig cfg = config();
        std::unique_ptr<AssetDatabase> assets = TestAssets::makeAssets({"creatures"});
        Random random{1};
        Registry registry;
        EventBus events;
        HealthService health{registry};
        std::unique_ptr<BattleDirector> director =
            std::make_unique<BattleDirector>(registry, health, *assets, events, random, cfg);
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
            registry.add<ActionComponent>(id); // the creature spawn's (D94)
            registry.add<ActorIntentComponent>(id); // every mover's (D94)
            registry.add<HealthComponent>(id, hp, hp);
            return id;
        }

        BattleDirector::DoneFn record()
        {
            return [this](BattleOutcome outcome) { outcomes.push_back(outcome); };
        }

        Result<void, BattleError> start(EntityID opponent) { return director->start({player, {opponent}}, record()); }

        Result<void, BattleError> startGroup(const std::vector<EntityID> &opponents, std::size_t atOnce)
        {
            return director->start({player, opponents, atOnce}, record());
        }

        // `count` wild opponents within 3 tiles of the player, the first one `wild`,
        // all with stats (the player too) and Tackle in slot 0.
        std::vector<EntityID> flock(int count)
        {
            const StatsComponent stats{10, 10, 10, 10, 10, {}};
            if (!registry.has<StatsComponent>(player))
                arm(player, "bulbasaur", 5, stats);
            std::vector<EntityID> birds;
            for (int i = 0; i < count; ++i)
            {
                const EntityID id = i == 0 ? wild : creature(2 * kTile, static_cast<float>(i) * 0.5f * kTile, 19);
                registry.add<WildComponent>(id);
                arm(id, "charmander", 5, stats);
                MovesetComponent &moves = registry.add<MovesetComponent>(id);
                moves.slots[0] = assets->handle<MoveMetadata>("tackle");
                moves.count = 1;
                birds.push_back(id);
            }
            return birds;
        }

        void startWild() { REQUIRE(start(wild).ok()); }

        // `id`'s attack press, looked up each time (another add to the pool may move it).
        std::optional<AttackRequest> &attackOf(EntityID id) { return registry.get<ActorIntentComponent>(id)->attack; }
        // `id`'s kept press (D99), looked up each time.
        const std::optional<KeptAttack> &keptOf(EntityID id) const { return registry.get<ActionComponent>(id)->kept; }
        void setCooldown(EntityID id, float seconds) { registry.get<CombatantComponent>(id)->cooldown = seconds; }

        void setHP(EntityID id, int hp) { registry.get<HealthComponent>(id)->currentHP = hp; }

        // Makes `id` a level `level` `species` with these battle stats (the
        // creature component's job in content; by hand here, to fix the inputs).
        void arm(EntityID id, const char *species, int level, StatsComponent stats)
        {
            CreatureComponent *creature = registry.get<CreatureComponent>(id);
            creature->species = assets->handle<Species>(species);
            creature->level = level;
            registry.add<StatsComponent>(id, stats);
        }

        MoveHit hit(EntityID attacker, EntityID target, const char *move = "tackle") const
        {
            return MoveHit{attacker, target, assets->handle<MoveMetadata>(move)};
        }

        int hp(EntityID id) const { return registry.get<HealthComponent>(id)->currentHP; }

        // Both sides armed, with 16 x 16 boxes indexed in `spatial`, and the
        // player knowing Tackle in slot 0.
        void readyToFight()
        {
            const StatsComponent stats{10, 10, 10, 10, 10, {}};
            arm(player, "bulbasaur", 5, stats);
            arm(wild, "charmander", 5, stats);
            for (EntityID id : {player, wild})
            {
                registry.add<CollisionComponent>(id, 0.f, 0.f, 16.f, 16.f);
                const auto *pos = registry.get<PositionComponent>(id);
                spatial.insert(id, registry.get<CollisionComponent>(id)->resolve(pos->x, pos->y));
            }
            MovesetComponent &moves = registry.add<MovesetComponent>(player);
            moves.slots[0] = assets->handle<MoveMetadata>("tackle");
            moves.count = 1;
        }

        // One fixed step of the battle's part of the schedule; the hits the motion appended.
        std::size_t step()
        {
            director->update(kStep);
            MoveMotionSystem::update(registry, navigation, spatial, hits, kStep);
            const std::size_t appended = hits.size();
            director->resolveHits(hits);
            return appended;
        }

        OpenNavigation navigation;
        SpatialIndex spatial;
        std::vector<MoveHit> hits;

        bool isCombatant(EntityID id) const
        {
            return registry.has<CombatantComponent>(id) || registry.has<HealthBarComponent>(id) ||
                   registry.has<BattleAIComponent>(id);
        }
        // Any of a battle's components, a reserve's too.
        bool involved(EntityID id) const { return isCombatant(id) || registry.has<ReserveComponent>(id); }
        // An opponent with all the components of a fighter, and not a reserve's.
        bool fights(EntityID id) const
        {
            return registry.has<CombatantComponent>(id) && registry.has<HealthBarComponent>(id) &&
                   registry.has<BattleAIComponent>(id) && !registry.has<ReserveComponent>(id);
        }
        // A reserve: no combatant, but its AI circles it.
        bool waits(EntityID id) const
        {
            return registry.has<ReserveComponent>(id) && registry.has<BattleAIComponent>(id) &&
                   !registry.has<CombatantComponent>(id) && !registry.has<HealthBarComponent>(id);
        }

        std::vector<EntityID> rosterIds() const
        {
            std::vector<EntityID> ids;
            for (const Opponent &opponent : director->opponents())
                ids.push_back(opponent.id);
            return ids;
        }
        int fightingCount() const
        {
            int count = 0;
            for (const Opponent &opponent : director->opponents())
                count += opponent.fighting ? 1 : 0;
            return count;
        }
    };

    // The facts about faints and the end, collected over several dispatches.
    struct GroupFacts
    {
        std::vector<EntityID> fainted;
        std::vector<EntityID> defeated;
        std::vector<BattleOutcome> ended;

        explicit GroupFacts(EventBus &events)
            : faints_(events.subscribe<CombatantFainted>([this](const CombatantFainted &e) { fainted.push_back(e.entity); })),
              defeats_(events.subscribe<OpponentDefeated>(
                  [this](const OpponentDefeated &e) { defeated.push_back(e.opponent); })),
              ends_(events.subscribe<BattleEnded>([this](const BattleEnded &e) { ended.push_back(e.outcome); }))
        {
        }
        GroupFacts(const GroupFacts &) = delete; // the callbacks capture `this`
        GroupFacts &operator=(const GroupFacts &) = delete;

    private:
        Subscription faints_;
        Subscription defeats_;
        Subscription ends_;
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
        CHECK(started[0].opponents == std::vector<EntityID>{f.wild});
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
        CHECK(ended[0].outcome == BattleOutcome::Won);

        f.director->update(kStep); // nothing runs any more
        CHECK(f.outcomes.size() == 1);
    }

    // ProgressionService needs it, and a defeated wild opponent is gone by then (E05, D65).
    TEST_CASE("HP lowered by other code: OpponentDefeated once, with what the opponent was: its species, level and wildness")
    {
        Fixture f;
        f.arm(f.wild, "charmander", 4, StatsComponent{10, 10, 10, 10, 10, {}});
        f.startWild();
        f.setHP(f.wild, 0);
        f.director->update(kStep);
        REQUIRE_FALSE(f.registry.alive(f.wild));

        f.director->update(kStep); // the battle is over: not told twice
        const auto defeated = TestEvents::drain<OpponentDefeated>(f.events);
        REQUIRE(defeated.size() == 1);
        CHECK(defeated[0].player == f.player);
        CHECK(defeated[0].opponent == f.wild);
        CHECK(defeated[0].species == f.assets->handle<Species>("charmander"));
        CHECK(defeated[0].level == 4);
        CHECK(defeated[0].wild);
    }

    TEST_CASE("an opponent that wasn't beaten isn't reported: no OpponentDefeated on Lost, Fled or Aborted")
    {
        for (const BattleOutcome outcome : {BattleOutcome::Lost, BattleOutcome::Fled, BattleOutcome::Aborted})
        {
            CAPTURE(static_cast<int>(outcome));
            Fixture f;
            f.startWild();
            if (outcome == BattleOutcome::Lost)
                f.setHP(f.player, 0);
            else if (outcome == BattleOutcome::Fled)
                f.registry.get<PositionComponent>(f.player)->x = 20 * kTile;
            else
                f.registry.destroy(f.wild);
            f.director->update(kStep);
            CHECK(f.outcomes == std::vector<BattleOutcome>{outcome});
            CHECK(TestEvents::drain<OpponentDefeated>(f.events).empty());
        }
    }

    TEST_CASE("a non-wild opponent at 0 HP is kept, without its combatant components")
    {
        Fixture f;
        EntityID tame = f.creature(kTile, 0.f, 12);
        REQUIRE(f.start(tame).ok());
        f.setHP(tame, 0);
        f.director->update(kStep);
        const auto defeated = TestEvents::drain<OpponentDefeated>(f.events);
        REQUIRE(defeated.size() == 1);
        CHECK(defeated[0].opponent == tame);
        CHECK_FALSE(defeated[0].wild);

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
                    ->start({f.player, {f.wild}},
                            [&](BattleOutcome)
                            {
                                restarted = f.director->start({f.player, {next}}, f.record()).ok();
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

    // --- resolveHits (B08) ---

    TEST_CASE("a hit on an opponent with 1 HP ends the battle Won: CombatantDamaged, CombatantFainted, OpponentDefeated, BattleEnded, in order")
    {
        Fixture f;
        f.arm(f.player, "bulbasaur", 5, StatsComponent{10, 10, 10, 10, 10, {}});
        f.arm(f.wild, "charmander", 5, StatsComponent{10, 10, 10, 10, 10, {}});
        f.startWild();
        f.events.dispatch(); // BattleStarted
        f.setHP(f.wild, 1);

        std::vector<std::string> facts;
        std::vector<Subscription> subs;
        subs.push_back(f.events.subscribe<CombatantDamaged>([&](const CombatantDamaged &e)
        {
            facts.push_back("damaged");
            CHECK(e.attacker == f.player);
            CHECK(e.target == f.wild);
            CHECK(e.hpLeft == 0);
        }));
        subs.push_back(f.events.subscribe<CombatantFainted>([&](const CombatantFainted &e)
        {
            facts.push_back("fainted");
            CHECK(e.entity == f.wild);
        }));
        subs.push_back(f.events.subscribe<OpponentDefeated>([&](const OpponentDefeated &e)
        {
            facts.push_back("defeated");
            CHECK(e.opponent == f.wild);
        }));
        subs.push_back(f.events.subscribe<BattleEnded>([&](const BattleEnded &e)
        {
            facts.push_back("ended");
            CHECK(e.outcome == BattleOutcome::Won);
        }));

        std::vector<MoveHit> hits{f.hit(f.player, f.wild)};
        f.director->resolveHits(hits);
        CHECK(hits.empty());
        CHECK_FALSE(f.director->isRunning());
        CHECK(f.outcomes == std::vector<BattleOutcome>{BattleOutcome::Won});
        CHECK_FALSE(f.registry.alive(f.wild)); // a wild loser is removed, as for any Won
        f.events.dispatch();
        CHECK(facts == std::vector<std::string>{"damaged", "fainted", "defeated", "ended"});
    }

    TEST_CASE("a physical hit uses Attack and Defense, and lowers HP by the formula")
    {
        Fixture f;
        f.arm(f.player, "bulbasaur", 5, StatsComponent{30, 10, 1, 10, 10, {}});
        f.arm(f.wild, "charmander", 5, StatsComponent{10, 10, 10, 200, 10, {}});
        f.setHP(f.wild, 19);
        f.startWild();

        // Tackle (normal, physical, 40) by a grass Bulbasaur on a fire/normal Charmander: no STAB, x1.
        DamageInput in{5, 40, 30, 10, 1.f, 1.f, 0.85f};
        const int least = DamageCalc::damage(in);
        in.roll = 1.f;
        const int most = DamageCalc::damage(in);
        REQUIRE(least == 9);
        REQUIRE(most == 11);

        std::vector<MoveHit> hits{f.hit(f.player, f.wild)};
        f.director->resolveHits(hits);
        const int dealt = 19 - f.hp(f.wild);
        CHECK(dealt >= least);
        CHECK(dealt <= most);
        CHECK(f.director->isRunning());

        const auto damaged = TestEvents::drain<CombatantDamaged>(f.events);
        REQUIRE(damaged.size() == 1);
        CHECK(damaged[0].move == "Tackle");
        CHECK(damaged[0].amount == dealt);
        CHECK(damaged[0].hpLeft == f.hp(f.wild));
        CHECK(damaged[0].effectiveness == 1.f);
        CHECK(damaged[0].position == Vec2f{2 * kTile, 0.f});
    }

    TEST_CASE("a special hit uses Sp. Attack and Sp. Defense, with STAB and the type chart")
    {
        Fixture f;
        f.arm(f.player, "bulbasaur", 5, StatsComponent{10, 1, 10, 10, 10, {}});
        f.arm(f.wild, "charmander", 5, StatsComponent{1, 10, 30, 10, 10, {}});
        f.setHP(f.player, 50);
        f.startWild();

        // Ember (fire, special, 40) by a fire Charmander: STAB x1.5, and x2 on a grass Bulbasaur.
        DamageInput in{5, 40, 30, 10, 1.5f, 2.f, 0.85f};
        const int least = DamageCalc::damage(in);
        in.roll = 1.f;
        const int most = DamageCalc::damage(in);
        REQUIRE(least == 28);
        REQUIRE(most == 33);

        std::vector<MoveHit> hits{f.hit(f.wild, f.player, "ember")};
        f.director->resolveHits(hits);
        const int dealt = 50 - f.hp(f.player);
        CHECK(dealt >= least); // Attack 1 against Defense 1 would do at most 15
        CHECK(dealt <= most);
        const auto damaged = TestEvents::drain<CombatantDamaged>(f.events);
        REQUIRE(damaged.size() == 1);
        CHECK(damaged[0].effectiveness == 2.f);
        CHECK(f.director->isRunning());
    }

    TEST_CASE("same-side hits, hits by or on non-combatants, on dead ids and without a move are ignored")
    {
        Fixture f;
        const StatsComponent stats{10, 10, 10, 10, 10};
        f.arm(f.player, "bulbasaur", 5, stats);
        f.arm(f.wild, "charmander", 5, stats);
        const EntityID bystander = f.creature(kTile, 0.f, 20);
        f.arm(bystander, "bulbasaur", 5, stats);
        const EntityID gone = f.creature(kTile, kTile, 20);
        f.registry.destroy(gone);
        f.startWild();
        f.events.dispatch();

        std::vector<MoveHit> hits{f.hit(f.player, f.player), f.hit(f.wild, f.wild),  f.hit(bystander, f.wild),
                                  f.hit(f.wild, bystander),  f.hit(gone, f.wild),    f.hit(f.player, gone),
                                  MoveHit{f.player, f.wild, {}}};
        f.director->resolveHits(hits);
        CHECK(hits.empty());
        CHECK(f.hp(f.player) == 24);
        CHECK(f.hp(f.wild) == 19);
        CHECK(f.hp(bystander) == 20);
        CHECK(f.director->isRunning());
        CHECK(TestEvents::drain<CombatantDamaged>(f.events).empty());
    }

    TEST_CASE("without a battle hits are dropped; after the hit that ends one, the rest of the step's hits are too")
    {
        Fixture f;
        const StatsComponent stats{10, 10, 10, 10, 10};
        f.arm(f.player, "bulbasaur", 5, stats);
        f.arm(f.wild, "charmander", 5, stats);

        std::vector<MoveHit> early{f.hit(f.player, f.wild)};
        f.director->resolveHits(early);
        CHECK(early.empty());
        CHECK(f.hp(f.wild) == 19);

        f.startWild();
        f.events.dispatch();
        f.setHP(f.player, 1);
        std::vector<MoveHit> hits{f.hit(f.wild, f.player), f.hit(f.player, f.wild)};
        f.director->resolveHits(hits);
        CHECK(f.outcomes == std::vector<BattleOutcome>{BattleOutcome::Lost});
        CHECK(f.hp(f.player) == 24); // a lost battle restores the player
        CHECK(f.hp(f.wild) == 19);   // the second hit came after the end
        const auto fainted = TestEvents::drain<CombatantFainted>(f.events);
        // drain dispatched everything: one fainted, the player
        REQUIRE(fainted.size() == 1);
        CHECK(fainted[0].entity == f.player);
    }

    // --- useMove (B09) ---

    TEST_CASE("useMove aimed at the target's centre: one MoveHit, damage, and the user ends at its origin")
    {
        Fixture f;
        f.readyToFight();
        f.startWild();
        // The wild one's box centre: (128, -8); the player's dash is 3 tiles of 64 px, 2 tiles away.
        REQUIRE(f.director->useMove(f.player, 0, {2 * kTile, -8.f}).ok());
        REQUIRE(dashing(f.registry, f.player));
        CHECK(f.registry.get<CombatantComponent>(f.player)->cooldown == doctest::Approx(0.8f)); // Tackle's

        std::size_t hits = 0;
        for (int i = 0; i < 120 && dashing(f.registry, f.player); ++i)
            hits += f.step();
        CHECK(hits == 1);
        CHECK_FALSE(dashing(f.registry, f.player));
        CHECK(f.registry.get<PositionComponent>(f.player)->x == 0.f);
        CHECK(f.registry.get<PositionComponent>(f.player)->y == 0.f);
        CHECK(f.hp(f.wild) < 19);
        CHECK(TestEvents::drain<CombatantDamaged>(f.events).size() == 1);
    }

    TEST_CASE("useMove refuses outside a battle, mid-dash, on cooldown and for an empty slot, and changes nothing")
    {
        Fixture f;
        f.readyToFight();
        CHECK(f.director->useMove(f.player, 0, {2 * kTile, 0.f}).error() == BattleError::NotInBattle);

        f.startWild();
        const EntityID bystander = f.creature(kTile, kTile, 10);
        CHECK(f.director->useMove(bystander, 0, {0.f, 0.f}).error() == BattleError::NotInBattle);
        CHECK(f.director->useMove(f.player, 1, {2 * kTile, 0.f}).error() == BattleError::NoSuchMove);
        CHECK(f.director->useMove(f.player, 7, {2 * kTile, 0.f}).error() == BattleError::NoSuchMove);
        CHECK(f.director->useMove(f.wild, 0, {0.f, 0.f}).error() == BattleError::NoSuchMove); // it has no moveset here
        CHECK_FALSE(dashing(f.registry, f.player));
        CHECK(f.registry.get<CombatantComponent>(f.player)->cooldown == 0.f);

        REQUIRE(f.director->useMove(f.player, 0, {2 * kTile, -8.f}).ok());
        CHECK(f.director->useMove(f.player, 0, {2 * kTile, -8.f}).error() == BattleError::Busy);
        for (int i = 0; i < 120 && dashing(f.registry, f.player); ++i)
            f.step();
        REQUIRE_FALSE(dashing(f.registry, f.player));
        REQUIRE(f.registry.get<CombatantComponent>(f.player)->cooldown > 0.f); // the dash is shorter than 0.8 s
        CHECK(f.director->useMove(f.player, 0, {2 * kTile, -8.f}).error() == BattleError::OnCooldown);

        while (f.registry.get<CombatantComponent>(f.player)->cooldown > 0.f)
            f.step();
        CHECK(f.director->useMove(f.player, 0, {2 * kTile, -8.f}).ok());
    }

    TEST_CASE("useMove refuses an airborne user (Airborne), changes nothing, and works again once it has landed")
    {
        Fixture f;
        f.readyToFight();
        f.startWild();
        auto &elevation = f.registry.add<ElevationComponent>(f.player);
        elevation.z = 30.f;
        elevation.mode = Airborne{0.f, 400.f, 0.1f};

        const auto refused = f.director->useMove(f.player, 0, {2 * kTile, -8.f});
        REQUIRE_FALSE(refused.ok());
        CHECK(refused.error() == BattleError::Airborne);
        CHECK(describe(BattleError::Airborne) == "the user is in the air");
        CHECK_FALSE(dashing(f.registry, f.player));
        CHECK(f.registry.get<CombatantComponent>(f.player)->cooldown == 0.f); // unchanged

        elevation.z = 0.f;
        elevation.mode = Grounded{};
        CHECK(f.director->useMove(f.player, 0, {2 * kTile, -8.f}).ok());
    }

    TEST_CASE("a hovering user may use a move (D114)")
    {
        Fixture f;
        f.readyToFight();
        f.startWild();
        auto &elevation = f.registry.add<ElevationComponent>(f.player);
        elevation.z = 12.f;
        elevation.mode = Hovering{12.f, 0.f};
        CHECK(f.director->useMove(f.player, 0, {2 * kTile, -8.f}).ok());
        CHECK(dashing(f.registry, f.player));
    }

    TEST_CASE("the dash goes towards the aim from the box's centre, and plays walk without an attack clip")
    {
        Fixture f;
        f.readyToFight();
        f.startWild();
        REQUIRE(f.director->useMove(f.player, 0, {0.f, 100.f}).ok()); // straight down from the centre (0, -8)
        const auto *dash = dashOf(f.registry, f.player);
        REQUIRE(dash != nullptr);
        CHECK(ActorAction::usingMove(f.registry.get<ActionComponent>(f.player))->clip == "walk"); // no animation set
        CHECK(dash->dir.x == doctest::Approx(0.f));
        CHECK(dash->dir.y == doctest::Approx(1.f));
        CHECK(dash->maxDistance == doctest::Approx(3 * kTile));
        CHECK(dash->speed == doctest::Approx(14 * kTile));
        CHECK(dash->origin == Vec2f{0.f, 0.f});
        CHECK(dash->reach == kUnbounded); // the fixture's Tackle has no reach and no windup
        CHECK(dash->windup == 0.f);
        CHECK(dash->phase == DashPhase::Out);
    }

    TEST_CASE("a dash with a reach and a windup starts in Windup, its reach in world px; the runner adds nothing")
    {
        auto motion = std::make_shared<DashMotion>();
        motion->range = 1.f;
        motion->speed = 14.f;
        motion->reach = 0.25f;
        motion->windup = 0.35f;
        MoveMetadata move;
        move.motion = motion;
        Registry registry;
        const EntityID user = registry.create();
        registry.add<PositionComponent>(user, 0.f, 0.f);

        const std::optional<MotionState> motionState =
            MoveRunner::withBuiltinMotions().prepare(move, MoveStart{user, {}, {kTile, 0.f}, kTile}, registry);
        REQUIRE(motionState.has_value());
        const auto *dash = std::get_if<DashState>(&*motionState);
        REQUIRE(dash != nullptr);
        CHECK(dash->reach == doctest::Approx(0.25f * kTile));
        CHECK(dash->windup == doctest::Approx(0.35f));
        CHECK(dash->phase == DashPhase::Windup);
        CHECK(dash->maxDistance == doctest::Approx(kTile));
        CHECK_FALSE(registry.has<ActionComponent>(user)); // prepare only builds the state (D92)

        Registry nowhere; // a user without a position can't dash
        const EntityID ghost = nowhere.create();
        CHECK_FALSE(MoveRunner::withBuiltinMotions().prepare(move, MoveStart{ghost, {}, {kTile, 0.f}, kTile}, nowhere).has_value());
    }

    TEST_CASE("useMove refuses a combatant without an ActionComponent (CannotAct) and gives it none")
    {
        Fixture f;
        f.readyToFight();
        f.startWild();
        f.registry.remove<ActionComponent>(f.player);
        const auto refused = f.director->useMove(f.player, 0, {2 * kTile, -8.f});
        REQUIRE_FALSE(refused.ok());
        CHECK(refused.error() == BattleError::CannotAct);
        CHECK(describe(BattleError::CannotAct) == "the user has no action state");
        CHECK_FALSE(f.registry.has<ActionComponent>(f.player));
        CHECK(f.registry.get<CombatantComponent>(f.player)->cooldown == 0.f);
    }

    TEST_CASE("a battle that ends mid-dash snaps the dasher back to its origin")
    {
        Fixture f;
        f.readyToFight();
        f.startWild();
        REQUIRE(f.director->useMove(f.player, 0, {0.f, 100.f}).ok()); // away from the wild one: no hit
        f.step();
        f.step();
        REQUIRE(f.registry.get<PositionComponent>(f.player)->y > 0.f);
        f.setHP(f.wild, 0); // B08 would do it with a hit
        f.registry.get<VelocityComponent>(f.player)->vy = 50.f; // MoveMotion faces it along the dash
        f.director->update(kStep); // the end interrupts the dash (D104): no MoveMotion step needed
        CHECK_FALSE(f.director->isRunning());
        CHECK_FALSE(dashing(f.registry, f.player));
        CHECK(f.registry.get<PositionComponent>(f.player)->y == 0.f);
        CHECK(f.registry.get<VelocityComponent>(f.player)->vy == 0.f);
        CHECK(f.registry.get<MovementStateComponent>(f.player)->current == MovementState::Idle);
    }

    TEST_CASE("a faint mid-dash puts the dasher back at its origin in resolveHits, the step of the hit (D104)")
    {
        Fixture f;
        f.readyToFight();
        f.startWild();
        REQUIRE(f.director->useMove(f.player, 0, {0.f, 100.f}).ok()); // away from the wild one
        f.step();
        f.step();
        REQUIRE(f.registry.get<PositionComponent>(f.player)->y > 0.f);
        f.setHP(f.player, 1);
        std::vector<MoveHit> hits{f.hit(f.wild, f.player)}; // the player faints mid-dash
        f.director->resolveHits(hits);
        REQUIRE(f.outcomes == std::vector<BattleOutcome>{BattleOutcome::Lost});
        CHECK_FALSE(dashing(f.registry, f.player));
        CHECK(std::holds_alternative<Ready>(f.registry.get<ActionComponent>(f.player)->state));
        CHECK(f.registry.get<PositionComponent>(f.player)->y == 0.f);
    }

    TEST_CASE("the end of a battle leaves a side using no move where it stands")
    {
        Fixture f;
        f.startWild();
        f.registry.get<PositionComponent>(f.player)->x = 40.f;
        f.setHP(f.wild, 0);
        f.director->update(kStep);
        REQUIRE_FALSE(f.director->isRunning());
        CHECK(f.registry.get<PositionComponent>(f.player)->x == 40.f);
    }

    // --- hurt (actor_state M05b) ---

    TEST_CASE("a hit that leaves HP hurts its target for hurtTime and stops it, on either side (D101, D106)")
    {
        Fixture f;
        f.readyToFight();
        f.startWild();
        std::vector<MoveHit> hits{f.hit(f.player, f.wild)};
        f.director->resolveHits(hits);
        REQUIRE(f.director->isRunning());
        const auto *action = f.registry.get<ActionComponent>(f.wild);
        REQUIRE(ActorAction::isHurt(action));
        CHECK(std::get<Hurt>(action->state).left == doctest::Approx(f.cfg.battle.hurtTime));
        CHECK(f.cfg.battle.hurtTime == doctest::Approx(0.2f)); // the built-in value
        CHECK(f.registry.get<VelocityComponent>(f.wild)->vx == 0.f);
        CHECK(f.registry.get<MovementStateComponent>(f.wild)->current == MovementState::Idle);
        CHECK_FALSE(ActorAction::isHurt(f.registry.get<ActionComponent>(f.player)));

        hits = {f.hit(f.wild, f.player)};
        f.director->resolveHits(hits);
        CHECK(ActorAction::isHurt(f.registry.get<ActionComponent>(f.player)));
    }

    TEST_CASE("Hurt runs down with the cooldowns in update and ends Ready")
    {
        Fixture f;
        f.readyToFight();
        f.startWild();
        std::vector<MoveHit> hits{f.hit(f.player, f.wild)};
        f.director->resolveHits(hits);
        for (int i = 0; i < 11; ++i) // 0.2 s is 12 steps
            f.director->update(kStep);
        CHECK(ActorAction::isHurt(f.registry.get<ActionComponent>(f.wild)));
        f.director->update(kStep);
        f.director->update(kStep);
        CHECK(std::holds_alternative<Ready>(f.registry.get<ActionComponent>(f.wild)->state));
    }

    TEST_CASE("a hit mid-dash interrupts it: back at its origin, hurt, with its cooldown given back (D103, D107)")
    {
        Fixture f;
        f.readyToFight();
        f.startWild();
        REQUIRE(f.director->useMove(f.player, 0, {0.f, 100.f}).ok()); // away from the wild one
        f.step();
        f.step();
        REQUIRE(f.registry.get<PositionComponent>(f.player)->y > 0.f);
        REQUIRE(f.registry.get<CombatantComponent>(f.player)->cooldown > 0.f);
        std::vector<MoveHit> hits{f.hit(f.wild, f.player)};
        f.director->resolveHits(hits);
        CHECK_FALSE(dashing(f.registry, f.player));
        CHECK(ActorAction::isHurt(f.registry.get<ActionComponent>(f.player)));
        CHECK(f.registry.get<PositionComponent>(f.player)->x == 0.f);
        CHECK(f.registry.get<PositionComponent>(f.player)->y == 0.f);
        CHECK(f.registry.get<CombatantComponent>(f.player)->cooldown == 0.f);
    }

    TEST_CASE("a hit on a side using no move leaves its cooldown alone")
    {
        Fixture f;
        f.readyToFight();
        f.startWild();
        f.setCooldown(f.player, 0.5f);
        std::vector<MoveHit> hits{f.hit(f.wild, f.player)};
        f.director->resolveHits(hits);
        CHECK(f.registry.get<CombatantComponent>(f.player)->cooldown == doctest::Approx(0.5f));
    }

    TEST_CASE("hits of one step are simultaneous: a trade hurts both (D106)")
    {
        Fixture f;
        f.readyToFight();
        f.startWild();
        std::vector<MoveHit> hits{f.hit(f.player, f.wild), f.hit(f.wild, f.player)};
        f.director->resolveHits(hits);
        CHECK(TestEvents::drain<CombatantDamaged>(f.events).size() == 2);
        CHECK(ActorAction::isHurt(f.registry.get<ActionComponent>(f.player)));
        CHECK(ActorAction::isHurt(f.registry.get<ActionComponent>(f.wild)));
    }

    TEST_CASE("a side that faints is not hurt: the battle's end leaves it Ready (D104, D106)")
    {
        Fixture f;
        f.readyToFight();
        f.startWild();
        f.setHP(f.player, 1);
        std::vector<MoveHit> hits{f.hit(f.wild, f.player)};
        f.director->resolveHits(hits);
        REQUIRE(f.outcomes == std::vector<BattleOutcome>{BattleOutcome::Lost});
        CHECK(std::holds_alternative<Ready>(f.registry.get<ActionComponent>(f.player)->state));
    }

    TEST_CASE("the battle's end leaves a hurt side Ready")
    {
        Fixture f;
        f.readyToFight();
        f.startWild();
        std::vector<MoveHit> hits{f.hit(f.wild, f.player)};
        f.director->resolveHits(hits);
        REQUIRE(ActorAction::isHurt(f.registry.get<ActionComponent>(f.player)));
        f.setHP(f.wild, 0);
        f.director->update(kStep);
        REQUIRE_FALSE(f.director->isRunning());
        CHECK(std::holds_alternative<Ready>(f.registry.get<ActionComponent>(f.player)->state));
    }

    TEST_CASE("useMove refuses a hurt user (Hurt) and changes nothing")
    {
        Fixture f;
        f.readyToFight();
        f.startWild();
        std::vector<MoveHit> hits{f.hit(f.wild, f.player)};
        f.director->resolveHits(hits);
        const Result<void, BattleError> used = f.director->useMove(f.player, 0, {2 * kTile, -8.f});
        REQUIRE_FALSE(used);
        CHECK(used.error() == BattleError::Hurt);
        CHECK(ActorAction::isHurt(f.registry.get<ActionComponent>(f.player)));
        CHECK(f.registry.get<CombatantComponent>(f.player)->cooldown == 0.f);
    }

    TEST_CASE("a press while hurt is kept and fires in the step Hurt ends (D105)")
    {
        Fixture f;
        f.readyToFight();
        f.startWild();
        std::vector<MoveHit> hits{f.hit(f.wild, f.player)};
        f.director->resolveHits(hits);
        f.attackOf(f.player) = AttackRequest{0, {2 * kTile, -8.f}};
        bool fired = false;
        for (int i = 0; i < 30 && !fired; ++i)
        {
            f.director->update(kStep);
            const bool hurt = ActorAction::isHurt(f.registry.get<ActionComponent>(f.player));
            fired = dashing(f.registry, f.player);
            CHECK(fired == !hurt); // it fires exactly in the step Hurt ends
            if (hurt)
                CHECK(f.keptOf(f.player).has_value());
        }
        CHECK(fired);
        CHECK_FALSE(f.keptOf(f.player).has_value());
    }

    // --- intents (B10) ---

    TEST_CASE("update uses a combatant's attack intent once, and clears it")
    {
        Fixture f;
        f.readyToFight();
        f.startWild();
        f.attackOf(f.player) = AttackRequest{0, {2 * kTile, -8.f}};
        f.director->update(kStep);
        CHECK(dashing(f.registry, f.player));
        CHECK(f.registry.get<CombatantComponent>(f.player)->cooldown == doctest::Approx(0.8f));
        CHECK_FALSE(f.attackOf(f.player).has_value());
        CHECK_FALSE(f.keptOf(f.player).has_value()); // it fired: nothing kept
    }

    TEST_CASE("a refused intent is cleared, and the opponent's intent goes through the same checks")
    {
        Fixture f;
        f.readyToFight();
        f.startWild();
        f.attackOf(f.player) = AttackRequest{2, {2 * kTile, -8.f}}; // empty slot
        f.attackOf(f.wild) = AttackRequest{0, {0.f, -8.f}}; // no moveset here
        f.director->update(kStep);
        CHECK_FALSE(dashing(f.registry, f.player));
        CHECK_FALSE(dashing(f.registry, f.wild));
        CHECK_FALSE(f.attackOf(f.player).has_value());
        CHECK_FALSE(f.attackOf(f.wild).has_value());
        CHECK_FALSE(f.keptOf(f.player).has_value()); // NoSuchMove isn't a moment: not kept
        CHECK_FALSE(f.keptOf(f.wild).has_value());
    }

    TEST_CASE("a combatant without an ActorIntentComponent is simply not used")
    {
        Fixture f;
        f.readyToFight();
        f.startWild();
        f.registry.remove<ActorIntentComponent>(f.player);
        f.director->update(kStep);
        CHECK(f.director->isRunning());
        CHECK_FALSE(dashing(f.registry, f.player));
        CHECK(f.registry.get<CombatantComponent>(f.player)->cooldown == 0.f);
        CHECK(f.director->useMove(f.player, 0, {2 * kTile, -8.f}).ok()); // it can still be told to act
    }

    TEST_CASE("no move starts in the step the battle ends")
    {
        Fixture f;
        f.readyToFight();
        f.startWild();
        f.attackOf(f.player) = AttackRequest{0, {2 * kTile, -8.f}};
        f.setHP(f.wild, 0);
        f.director->update(kStep);
        CHECK_FALSE(f.director->isRunning());
        CHECK_FALSE(dashing(f.registry, f.player));
    }

    // --- the kept press (actor_state M04, D99) ---

    TEST_CASE("a press while busy is kept and fires in the step after the dash ends")
    {
        Fixture f;
        f.cfg.battle.attackBuffer = 1.f; // longer than the fixture's dash (about 0.43 s)
        f.readyToFight();
        f.startWild();
        REQUIRE(f.director->useMove(f.player, 0, {0.f, 100.f}).ok()); // away from the wild one: no hit
        f.setCooldown(f.player, 0.f); // only Busy refuses

        f.attackOf(f.player) = AttackRequest{0, {2 * kTile, -8.f}};
        f.step();
        CHECK_FALSE(f.attackOf(f.player).has_value());
        REQUIRE(f.keptOf(f.player).has_value());
        CHECK(f.keptOf(f.player)->aim == Vec2f{2 * kTile, -8.f});
        CHECK(f.keptOf(f.player)->left == doctest::Approx(1.f - kStep));

        int steps = 0;
        while (dashing(f.registry, f.player) && steps < 120)
        {
            f.step(); // refused Busy each step: kept
            ++steps;
        }
        REQUIRE_FALSE(dashing(f.registry, f.player)); // the dash ended in MoveMotion, after BattleCommands
        REQUIRE(f.keptOf(f.player).has_value());

        f.step();
        const auto *dash = dashOf(f.registry, f.player);
        REQUIRE(dash != nullptr);
        CHECK(dash->dir.x == doctest::Approx(1.f)); // the kept aim, to the right
        CHECK_FALSE(f.keptOf(f.player).has_value());
        CHECK(f.registry.get<CombatantComponent>(f.player)->cooldown == doctest::Approx(0.8f));
    }

    TEST_CASE("a press on cooldown is kept and fires in the step the cooldown reaches 0")
    {
        Fixture f;
        f.readyToFight();
        f.startWild();
        f.setCooldown(f.player, 2.5f * kStep);
        f.attackOf(f.player) = AttackRequest{0, {2 * kTile, -8.f}};

        f.director->update(kStep); // 1.5 steps of cooldown left: refused, kept
        CHECK_FALSE(dashing(f.registry, f.player));
        CHECK(f.keptOf(f.player).has_value());
        f.director->update(kStep); // 0.5 left
        CHECK_FALSE(dashing(f.registry, f.player));
        f.director->update(kStep); // 0: ready in this step
        CHECK(dashing(f.registry, f.player));
        CHECK_FALSE(f.keptOf(f.player).has_value());
    }

    TEST_CASE("a press in the air is kept and fires in the step it is on the ground again")
    {
        Fixture f;
        f.readyToFight();
        f.startWild();
        f.registry.add<ElevationComponent>(f.player).mode = Airborne{0.f, 400.f, 0.1f};
        f.attackOf(f.player) = AttackRequest{0, {2 * kTile, -8.f}};
        f.director->update(kStep);
        CHECK_FALSE(dashing(f.registry, f.player));
        CHECK(f.keptOf(f.player).has_value());
        f.director->update(kStep);
        CHECK(f.keptOf(f.player).has_value());

        f.registry.get<ElevationComponent>(f.player)->mode = Grounded{}; // MovementSystem lands it before BattleCommands
        f.director->update(kStep);
        CHECK(dashing(f.registry, f.player));
        CHECK_FALSE(f.keptOf(f.player).has_value());
    }

    TEST_CASE("a kept press is dropped when its buffer runs out, and doesn't fire later")
    {
        Fixture f; // attackBuffer 0.25 s: about 15 steps
        f.readyToFight();
        f.startWild();
        f.setCooldown(f.player, 1.f);
        f.attackOf(f.player) = AttackRequest{0, {2 * kTile, -8.f}};
        for (int i = 0; i < 12; ++i) // 0.2 s
            f.director->update(kStep);
        REQUIRE(f.keptOf(f.player).has_value());
        CHECK(f.keptOf(f.player)->left == doctest::Approx(0.25f - 12 * kStep));
        for (int i = 0; i < 6; ++i) // 0.3 s in all
            f.director->update(kStep);
        CHECK_FALSE(f.keptOf(f.player).has_value());

        while (f.registry.get<CombatantComponent>(f.player)->cooldown > 0.f)
            f.director->update(kStep);
        f.director->update(kStep);
        CHECK_FALSE(dashing(f.registry, f.player));
    }

    TEST_CASE("a newer press replaces the kept one, with its own aim and its own time")
    {
        Fixture f;
        f.readyToFight();
        f.startWild();
        f.setCooldown(f.player, 1.f);
        f.attackOf(f.player) = AttackRequest{0, {0.f, 100.f}};
        for (int i = 0; i < 5; ++i)
            f.director->update(kStep);
        f.attackOf(f.player) = AttackRequest{0, {2 * kTile, -8.f}};
        f.director->update(kStep);
        REQUIRE(f.keptOf(f.player).has_value());
        CHECK(f.keptOf(f.player)->aim == Vec2f{2 * kTile, -8.f});
        CHECK(f.keptOf(f.player)->left == doctest::Approx(0.25f - kStep));

        f.setCooldown(f.player, 0.f);
        f.director->update(kStep);
        const auto *dash = dashOf(f.registry, f.player);
        REQUIRE(dash != nullptr);
        CHECK(dash->dir.x == doctest::Approx(1.f)); // the newer aim; the older one never fires
        CHECK_FALSE(f.keptOf(f.player).has_value());
    }

    TEST_CASE("a kept press that becomes another refusal is dropped")
    {
        Fixture f;
        f.readyToFight();
        f.startWild();
        f.setCooldown(f.player, 1.f);
        f.attackOf(f.player) = AttackRequest{0, {2 * kTile, -8.f}};
        f.director->update(kStep);
        REQUIRE(f.keptOf(f.player).has_value());
        f.registry.get<MovesetComponent>(f.player)->count = 0; // the slot holds no move now
        f.registry.get<MovesetComponent>(f.player)->slots[0] = {};
        f.setCooldown(f.player, 0.f);
        f.director->update(kStep);
        CHECK_FALSE(dashing(f.registry, f.player));
        CHECK_FALSE(f.keptOf(f.player).has_value());
    }

    TEST_CASE("the battle's end drops the kept press")
    {
        Fixture f;
        f.readyToFight();
        f.startWild();
        f.setCooldown(f.player, 1.f);
        f.attackOf(f.player) = AttackRequest{0, {2 * kTile, -8.f}};
        f.director->update(kStep);
        REQUIRE(f.keptOf(f.player).has_value());
        f.setHP(f.wild, 0);
        f.director->update(kStep);
        CHECK_FALSE(f.director->isRunning());
        CHECK_FALSE(f.keptOf(f.player).has_value());
    }

    TEST_CASE("the opponent's press is kept the same way")
    {
        Fixture f;
        f.readyToFight();
        MovesetComponent &moves = f.registry.add<MovesetComponent>(f.wild);
        moves.slots[0] = f.assets->handle<MoveMetadata>("tackle");
        moves.count = 1;
        f.startWild();
        f.setCooldown(f.wild, 1.5f * kStep);
        f.attackOf(f.wild) = AttackRequest{0, {0.f, -8.f}};
        f.director->update(kStep);
        CHECK_FALSE(dashing(f.registry, f.wild));
        CHECK(f.keptOf(f.wild).has_value());
        f.director->update(kStep);
        CHECK(dashing(f.registry, f.wild));
    }

    TEST_CASE("start gives the opponent's AI the reach of its slot-0 dash in world px")
    {
        Fixture f;
        MovesetComponent &moves = f.registry.add<MovesetComponent>(f.wild);
        moves.slots[0] = f.assets->handle<MoveMetadata>("tackle"); // the fixture's: a dash of 3 tiles
        moves.count = 1;
        f.startWild();
        const auto *ai = f.registry.get<BattleAIComponent>(f.wild);
        REQUIRE(ai != nullptr);
        CHECK(ai->preferredRange == doctest::Approx(3 * kTile));
        CHECK(ai->thinkTimer == 0.f);
    }

    TEST_CASE("an opponent with no move gets no reach")
    {
        Fixture f;
        f.startWild(); // no MovesetComponent
        const auto *ai = f.registry.get<BattleAIComponent>(f.wild);
        REQUIRE(ai != nullptr);
        CHECK(ai->preferredRange == 0.f);
    }

    TEST_CASE("the end stops the opponent its AI was walking, and leaves the player's velocity alone")
    {
        Fixture f;
        f.startWild();
        f.registry.get<VelocityComponent>(f.wild)->vx = 50.f; // BattleAISystem walking it
        f.registry.get<MovementStateComponent>(f.wild)->current = MovementState::Walking;
        f.registry.get<VelocityComponent>(f.player)->vx = 20.f; // the player's input
        f.setHP(f.player, 0);
        f.director->update(kStep);

        REQUIRE(f.outcomes == std::vector<BattleOutcome>{BattleOutcome::Lost});
        CHECK(f.registry.get<VelocityComponent>(f.wild)->vx == 0.f);
        CHECK(f.registry.get<MovementStateComponent>(f.wild)->current == MovementState::Idle);
        CHECK(f.registry.get<VelocityComponent>(f.player)->vx == 20.f);
    }

    // --- several opponents (group_battle G02, D127, D130, D136, D137) ---

    TEST_CASE("the battle's area is a circle around the player, a margin beyond the reserves', and goes with it (D139)")
    {
        Fixture f;
        f.cfg.battle.reserveCircle = 3.f;
        f.cfg.battle.areaMargin = 0.5f;
        CHECK_FALSE(f.director->area().has_value());
        f.startWild();
        REQUIRE(f.director->area().has_value());
        CHECK(f.director->area()->shape == BattleArea::Shape::Circle);
        CHECK(f.director->area()->center == Vec2f{0.f, 0.f});
        CHECK(f.director->area()->radius() == 3.5f * kTile);

        PositionComponent *at = f.registry.get<PositionComponent>(f.player);
        at->x = 10.f;
        at->y = -20.f;
        CHECK(f.director->area()->center == Vec2f{10.f, -20.f});

        f.setHP(f.wild, 0);
        f.director->update(kStep);
        REQUIRE_FALSE(f.director->isRunning());
        CHECK_FALSE(f.director->area().has_value());
    }

    TEST_CASE("a battle given an area stays there, whatever the player does, and the next one without goes with the player (D141)")
    {
        Fixture f;
        const engine::FloatRect field{{-100.f, -50.f}, {400.f, 200.f}};
        BattleSetup setup{f.player, {f.wild}};
        setup.area = BattleArea::rectangle(field);
        REQUIRE(f.director->start(setup, f.record()).ok());
        f.registry.get<PositionComponent>(f.player)->x = 60.f;
        f.director->update(kStep);
        REQUIRE(f.director->isRunning());
        REQUIRE(f.director->area().has_value());
        CHECK(f.director->area()->shape == BattleArea::Shape::Rectangle);
        CHECK(f.director->area()->bounds() == field);

        f.setHP(f.player, 0);
        f.director->update(kStep); // Lost: the wild one stays, the player's HP is back
        REQUIRE_FALSE(f.director->isRunning());
        CHECK_FALSE(f.director->area().has_value());

        f.startWild();
        CHECK(f.director->area()->shape == BattleArea::Shape::Circle);
        CHECK(f.director->area()->center == Vec2f{60.f, 0.f});
    }

    TEST_CASE("the battle's area stays where the player's dash started")
    {
        Fixture f;
        f.readyToFight();
        f.startWild();
        REQUIRE(f.director->useMove(f.player, 0, {0.f, 100.f}).ok()); // away from the wild one
        f.step();
        f.step();
        REQUIRE(f.registry.get<PositionComponent>(f.player)->y > 0.f);
        CHECK(f.director->area()->center == Vec2f{0.f, 0.f});
    }

    TEST_CASE("three of five opponents fight and two wait in reserve, in the order of the setup")
    {
        Fixture f;
        const std::vector<EntityID> birds = f.flock(5);
        REQUIRE(f.startGroup(birds, 3).ok());

        CHECK(f.rosterIds() == birds);
        for (std::size_t i = 0; i < birds.size(); ++i)
        {
            CAPTURE(i);
            CHECK(f.director->opponents()[i].fighting == (i < 3));
            CHECK(f.fights(birds[i]) == (i < 3));
            CHECK(f.waits(birds[i]) == (i >= 3));
            CHECK(f.registry.get<BattleAIComponent>(birds[i])->order == static_cast<int>(i));
        }
        CHECK(f.registry.get<CombatantComponent>(birds[2])->side == BattleSide::Opponent);
        CHECK(f.registry.get<VelocityComponent>(birds[2])->vx == 0.f); // who fights is stopped
        CHECK(f.registry.get<VelocityComponent>(birds[3])->vx == 3.f); // a reserve isn't
        CHECK(f.isCombatant(f.player));
        CHECK_FALSE(f.registry.has<ReserveComponent>(f.player));

        const auto started = TestEvents::drain<BattleStarted>(f.events);
        REQUIRE(started.size() == 1);
        CHECK(started[0].player == f.player);
        CHECK(started[0].opponents == birds);
    }

    TEST_CASE("with room for everyone all fight; one at a time is the default, and 0 counts as 1")
    {
        for (const auto &[atOnce, fighting] : std::vector<std::pair<std::size_t, int>>{{9, 3}, {2, 2}, {1, 1}, {0, 1}})
        {
            CAPTURE(atOnce);
            Fixture f;
            REQUIRE(f.startGroup(f.flock(3), atOnce).ok());
            CHECK(f.fightingCount() == fighting);
            CHECK(f.registry.collect<ReserveComponent>().size() == static_cast<std::size_t>(3 - fighting));
        }
        CHECK(BattleSetup{}.atOnce == 1);
    }

    TEST_CASE("an opponent that faints leaves and the next reserve joins in the same step, its AI with its reach")
    {
        Fixture f;
        const std::vector<EntityID> birds = f.flock(5);
        REQUIRE(f.startGroup(birds, 3).ok());
        GroupFacts facts(f.events);
        auto *circler = f.registry.get<BattleAIComponent>(birds[3]); // as if it had circled for a while
        circler->side = -1.f;
        circler->circling = true;
        circler->turnTime = 9.f;
        f.setHP(birds[1], 1);

        std::vector<MoveHit> hits{f.hit(f.player, birds[1])};
        f.director->resolveHits(hits);

        CHECK(f.director->isRunning());
        CHECK(f.outcomes.empty());
        CHECK_FALSE(f.registry.alive(birds[1]));
        CHECK(f.rosterIds() == std::vector<EntityID>{birds[0], birds[2], birds[3], birds[4]});
        CHECK(f.fights(birds[3]));
        CHECK_FALSE(f.waits(birds[3]));
        CHECK(f.waits(birds[4]));
        CHECK(f.fightingCount() == 3);
        const BattleAIComponent &joined = *f.registry.get<BattleAIComponent>(birds[3]);
        CHECK(joined.preferredRange == doctest::Approx(3 * kTile));
        CHECK(joined.order == 3);
        CHECK(joined.turn == BattleTurn::Waiting); // it waits for its turn from now on
        CHECK(joined.turnTime == 0.f);
        CHECK_FALSE(joined.circling);
        CHECK(f.registry.get<CombatantComponent>(birds[3])->cooldown == 0.f);
        CHECK(f.registry.get<VelocityComponent>(birds[3])->vx == 0.f);
        CHECK(f.registry.get<MovementStateComponent>(birds[3])->current == MovementState::Idle);

        f.events.dispatch();
        CHECK(facts.fainted == std::vector<EntityID>{birds[1]});
        CHECK(facts.defeated == std::vector<EntityID>{birds[1]});
        CHECK(facts.ended.empty());

        // HP lowered by other code: the same, in update.
        f.setHP(birds[0], 0);
        f.director->update(kStep);
        CHECK(f.director->isRunning());
        CHECK(f.fights(birds[4]));
        CHECK(f.registry.collect<ReserveComponent>().empty());
        f.events.dispatch();
        CHECK(facts.defeated == std::vector<EntityID>{birds[1], birds[0]});
    }

    TEST_CASE("Won only after the last opponent fainted, each reported once")
    {
        Fixture f;
        const std::vector<EntityID> birds = f.flock(5);
        REQUIRE(f.startGroup(birds, 3).ok());
        GroupFacts facts(f.events);
        for (EntityID bird : birds)
        {
            REQUIRE(f.director->isRunning());
            REQUIRE(f.fights(bird)); // it has joined by now
            f.setHP(bird, 1);
            std::vector<MoveHit> hits{f.hit(f.player, bird)};
            f.director->resolveHits(hits);
        }
        CHECK_FALSE(f.director->isRunning());
        CHECK(f.director->opponents().empty());
        CHECK_FALSE(f.isCombatant(f.player));
        CHECK(f.outcomes == std::vector<BattleOutcome>{BattleOutcome::Won});
        f.events.dispatch();
        CHECK(facts.defeated == birds);
        CHECK(facts.ended == std::vector<BattleOutcome>{BattleOutcome::Won});
    }

    TEST_CASE("two faints in one step: both are defeated and two reserves join")
    {
        for (const bool byHits : {true, false})
        {
            CAPTURE(byHits);
            Fixture f;
            const std::vector<EntityID> birds = f.flock(5);
            REQUIRE(f.startGroup(birds, 3).ok());
            GroupFacts facts(f.events);
            if (byHits)
            {
                f.setHP(birds[0], 1);
                f.setHP(birds[2], 1);
                std::vector<MoveHit> hits{f.hit(f.player, birds[0]), f.hit(f.player, birds[2])};
                f.director->resolveHits(hits);
            }
            else
            {
                f.setHP(birds[0], 0);
                f.setHP(birds[2], 0);
                f.director->update(kStep);
            }
            CHECK(f.director->isRunning());
            CHECK(f.rosterIds() == std::vector<EntityID>{birds[1], birds[3], birds[4]});
            CHECK(f.fightingCount() == 3);
            CHECK(f.registry.collect<ReserveComponent>().empty());
            f.events.dispatch();
            CHECK(facts.defeated == std::vector<EntityID>{birds[0], birds[2]});
        }
    }

    TEST_CASE("a hit by or on an opponent an earlier hit of the step beat is ignored, wild or not")
    {
        for (const bool wild : {true, false})
        {
            CAPTURE(wild);
            Fixture f;
            const std::vector<EntityID> birds = f.flock(3);
            if (!wild)
                f.registry.remove<WildComponent>(birds[0]);
            REQUIRE(f.startGroup(birds, 2).ok());
            f.setHP(birds[0], 1);
            std::vector<MoveHit> hits{f.hit(f.player, birds[0]), f.hit(birds[0], f.player), f.hit(f.player, birds[0])};
            f.director->resolveHits(hits);

            CHECK(f.registry.alive(birds[0]) != wild);
            CHECK(f.hp(f.player) == 24);
            CHECK(f.director->isRunning());
            CHECK(TestEvents::drain<CombatantDamaged>(f.events).size() == 1);
        }
    }

    TEST_CASE("both out of HP in one step: Won against the last opponent, Lost if others are left, the beaten one defeated")
    {
        Fixture f;
        const std::vector<EntityID> birds = f.flock(3);
        REQUIRE(f.startGroup(birds, 1).ok());
        GroupFacts facts(f.events);
        f.setHP(birds[0], 0);
        f.setHP(f.player, 0);
        f.director->update(kStep);

        CHECK(f.outcomes == std::vector<BattleOutcome>{BattleOutcome::Lost});
        CHECK_FALSE(f.registry.alive(birds[0]));
        CHECK(f.hp(f.player) == 24);
        f.events.dispatch();
        CHECK(facts.defeated == std::vector<EntityID>{birds[0]});
        CHECK(facts.ended == std::vector<BattleOutcome>{BattleOutcome::Lost});

        REQUIRE(f.startGroup({birds[2]}, 1).ok());
        f.setHP(birds[2], 0);
        f.setHP(f.player, 0);
        f.director->update(kStep);
        CHECK(f.outcomes == std::vector<BattleOutcome>{BattleOutcome::Lost, BattleOutcome::Won});
    }

    TEST_CASE("Fled when every fighting opponent is beyond the flee distance; a near reserve doesn't count")
    {
        Fixture f;
        const std::vector<EntityID> birds = f.flock(3);
        f.registry.get<PositionComponent>(birds[0])->x = 2 * kTile;
        f.registry.get<PositionComponent>(birds[1])->x = -2 * kTile;
        f.registry.get<PositionComponent>(birds[2])->x = 10 * kTile;
        for (EntityID bird : birds)
            f.registry.get<PositionComponent>(bird)->y = 0.f;
        REQUIRE(f.startGroup(birds, 2).ok());

        f.registry.get<PositionComponent>(f.player)->x = 5 * kTile; // 3 and 7 tiles away
        f.director->update(kStep);
        CHECK(f.director->isRunning());

        f.registry.get<PositionComponent>(f.player)->x = 9 * kTile; // 7 and 11, and 1 from the reserve
        f.director->update(kStep);
        CHECK(f.outcomes == std::vector<BattleOutcome>{BattleOutcome::Fled});
    }

    TEST_CASE("a reserve that joins near the player keeps the battle going, though the others are far")
    {
        Fixture f;
        const std::vector<EntityID> birds = f.flock(2);
        REQUIRE(f.startGroup(birds, 1).ok());
        f.registry.get<PositionComponent>(birds[0])->x = 20 * kTile;
        f.setHP(birds[0], 0);
        f.director->update(kStep);
        CHECK(f.director->isRunning());
        CHECK(f.fights(birds[1]));
    }

    TEST_CASE("an opponent destroyed by other code is replaced and not reported; the last one aborts the battle")
    {
        Fixture f;
        const std::vector<EntityID> birds = f.flock(4);
        REQUIRE(f.startGroup(birds, 1).ok());
        GroupFacts facts(f.events);

        f.registry.destroy(birds[0]);
        f.registry.destroy(birds[2]); // a reserve
        f.director->update(kStep);
        CHECK(f.director->isRunning());
        CHECK(f.rosterIds() == std::vector<EntityID>{birds[1], birds[3]});
        CHECK(f.fights(birds[1]));
        CHECK(f.waits(birds[3]));

        f.setHP(birds[1], 0); // one beaten in between doesn't make it a win
        f.director->update(kStep);
        REQUIRE(f.fights(birds[3]));
        f.registry.destroy(birds[3]);
        f.director->update(kStep);
        CHECK(f.outcomes == std::vector<BattleOutcome>{BattleOutcome::Aborted});
        CHECK_FALSE(f.isCombatant(f.player));
        f.events.dispatch();
        CHECK(facts.defeated == std::vector<EntityID>{birds[1]});
        CHECK(facts.ended == std::vector<BattleOutcome>{BattleOutcome::Aborted});
    }

    TEST_CASE("the player destroyed by other code aborts the battle and releases every opponent")
    {
        Fixture f;
        const std::vector<EntityID> birds = f.flock(3);
        REQUIRE(f.startGroup(birds, 2).ok());
        f.registry.destroy(f.player);
        f.director->update(kStep);
        CHECK(f.outcomes == std::vector<BattleOutcome>{BattleOutcome::Aborted});
        for (EntityID bird : birds)
            CHECK_FALSE(f.involved(bird));
    }

    TEST_CASE("the end releases fighters and reserves, and the survivors keep their HP")
    {
        for (const BattleOutcome outcome : {BattleOutcome::Lost, BattleOutcome::Fled, BattleOutcome::Aborted})
        {
            CAPTURE(static_cast<int>(outcome));
            Fixture f;
            const std::vector<EntityID> birds = f.flock(4);
            REQUIRE(f.startGroup(birds, 2).ok());
            f.setHP(birds[0], 7);
            f.setHP(birds[1], 5);
            if (outcome == BattleOutcome::Lost)
                f.setHP(f.player, 0);
            else if (outcome == BattleOutcome::Fled)
                f.registry.get<PositionComponent>(f.player)->x = 30 * kTile;
            else
                f.events.publish(MapLoaded{"second", EntityID{}, EntityID{}}); // here the entities live on
            f.events.dispatch();
            f.director->update(kStep);

            CHECK_FALSE(f.director->isRunning());
            CHECK(f.director->opponents().empty());
            CHECK_FALSE(f.involved(f.player));
            for (EntityID bird : birds)
            {
                REQUIRE(f.registry.alive(bird));
                CHECK_FALSE(f.involved(bird));
            }
            CHECK(f.hp(birds[0]) == 7);
            CHECK(f.hp(birds[1]) == 5);
            CHECK(f.hp(birds[2]) == 19);
        }
    }

    TEST_CASE("a reserve can't use a move, isn't used, and can't be hit until it joins")
    {
        Fixture f;
        const std::vector<EntityID> birds = f.flock(2);
        REQUIRE(f.startGroup(birds, 1).ok());
        CHECK(f.director->useMove(birds[1], 0, {0.f, 0.f}).error() == BattleError::NotInBattle);
        f.attackOf(birds[1]) = AttackRequest{0, {0.f, 0.f}};
        f.director->update(kStep);
        CHECK_FALSE(dashing(f.registry, birds[1]));

        std::vector<MoveHit> hits{f.hit(f.player, birds[1]), f.hit(birds[1], f.player)};
        f.director->resolveHits(hits);
        CHECK(f.hp(birds[1]) == 19);
        CHECK(f.hp(f.player) == 24);

        f.attackOf(birds[1]).reset(); // its brain sets one again after it joined
        f.setHP(birds[0], 0);
        f.director->update(kStep);
        CHECK(f.director->useMove(birds[1], 0, {0.f, 0.f}).ok());
    }

    TEST_CASE("a reserve without HP is defeated where it waits, and never joins")
    {
        Fixture f;
        const std::vector<EntityID> birds = f.flock(3);
        REQUIRE(f.startGroup(birds, 1).ok());
        GroupFacts facts(f.events);
        f.setHP(birds[1], 0);
        f.director->update(kStep);
        CHECK(f.rosterIds() == std::vector<EntityID>{birds[0], birds[2]});
        CHECK_FALSE(f.registry.alive(birds[1]));
        CHECK(f.waits(birds[2]));
        f.events.dispatch();
        CHECK(facts.defeated == std::vector<EntityID>{birds[1]});
    }

    TEST_CASE("every fighting opponent has its own cooldown and press")
    {
        Fixture f;
        const std::vector<EntityID> birds = f.flock(3);
        REQUIRE(f.startGroup(birds, 2).ok());
        f.setCooldown(birds[0], 0.5f);
        f.attackOf(birds[0]) = AttackRequest{0, {0.f, 0.f}};
        f.attackOf(birds[1]) = AttackRequest{0, {0.f, 0.f}};
        f.director->update(0.25f);
        CHECK(f.registry.get<CombatantComponent>(birds[0])->cooldown == doctest::Approx(0.25f));
        CHECK_FALSE(dashing(f.registry, birds[0]));
        CHECK(dashing(f.registry, birds[1]));
    }

    TEST_CASE("a faint that doesn't end the battle leaves the player's dash alone")
    {
        Fixture f;
        f.readyToFight();
        const EntityID second = f.creature(0.f, 3 * kTile, 19);
        REQUIRE(f.startGroup({f.wild, second}, 1).ok());
        f.setHP(f.wild, 1);
        REQUIRE(f.director->useMove(f.player, 0, {2 * kTile, -8.f}).ok());
        for (int i = 0; i < 120 && f.registry.alive(f.wild); ++i)
            f.step();
        REQUIRE_FALSE(f.registry.alive(f.wild));
        f.spatial.remove(f.wild); // the session's battle stages do it
        CHECK(f.fights(second));
        CHECK(dashing(f.registry, f.player)); // on its way back
        CHECK(f.registry.get<PositionComponent>(f.player)->x > 0.f);

        for (int i = 0; i < 120 && dashing(f.registry, f.player); ++i)
            f.step();
        CHECK_FALSE(dashing(f.registry, f.player));
        CHECK(f.registry.get<PositionComponent>(f.player)->x == 0.f);
        CHECK(f.director->isRunning());
    }

    TEST_CASE("an opponent beaten mid-dash is put back at its origin while the battle goes on (D104)")
    {
        Fixture f;
        const std::vector<EntityID> birds = f.flock(2);
        f.registry.remove<WildComponent>(birds[0]); // kept, to look at it
        REQUIRE(f.startGroup(birds, 1).ok());
        const float home = f.registry.get<PositionComponent>(birds[0])->x;
        REQUIRE(f.director->useMove(birds[0], 0, {home + 100.f, 0.f}).ok()); // away from the player
        f.step();
        f.step();
        REQUIRE(f.registry.get<PositionComponent>(birds[0])->x != home);
        f.setHP(birds[0], 0);
        f.director->update(kStep);
        CHECK(f.director->isRunning());
        CHECK_FALSE(dashing(f.registry, birds[0]));
        CHECK(f.registry.get<PositionComponent>(birds[0])->x == home);
        CHECK_FALSE(f.involved(birds[0]));
    }

    TEST_CASE("MapLoaded after the registry was cleared forgets the whole roster")
    {
        Fixture f;
        REQUIRE(f.startGroup(f.flock(5), 3).ok());
        f.registry.clear(); // what the map load did before publishing MapLoaded
        f.events.publish(MapLoaded{"second", EntityID{}, EntityID{}});
        f.events.dispatch();
        CHECK_FALSE(f.director->isRunning());
        CHECK(f.director->opponents().empty());
        CHECK(f.outcomes.empty());

        f.player = f.creature(0.f, 0.f, 24); // the new map's player
        f.arm(f.player, "bulbasaur", 5, StatsComponent{10, 10, 10, 10, 10, {}});
        f.wild = f.creature(2 * kTile, 0.f, 19);
        const std::vector<EntityID> birds = f.flock(2);
        REQUIRE(f.startGroup(birds, 1).ok());
        CHECK(f.rosterIds() == birds);
    }

    TEST_CASE("onDone may start the next battle with the survivors; the rest of the step's hits don't reach it")
    {
        Fixture f;
        const std::vector<EntityID> birds = f.flock(3);
        bool restarted = false;
        const auto again = [&](BattleOutcome outcome)
        {
            CHECK(outcome == BattleOutcome::Lost);
            CHECK_FALSE(f.director->isRunning()); // all of the first battle is gone
            CHECK(f.director->opponents().empty());
            CHECK(f.registry.collect<ReserveComponent>().empty());
            restarted = f.startGroup({birds[2], birds[1]}, 1).ok();
        };
        REQUIRE(f.director->start({f.player, birds, 2}, again).ok());
        f.setHP(f.player, 1);
        std::vector<MoveHit> hits{f.hit(birds[0], f.player), f.hit(birds[2], f.player)};
        f.director->resolveHits(hits);

        REQUIRE(restarted);
        CHECK(hits.empty());
        CHECK(f.director->isRunning());
        CHECK(f.rosterIds() == std::vector<EntityID>{birds[2], birds[1]});
        CHECK(f.fights(birds[2]));
        CHECK(f.waits(birds[1]));
        CHECK_FALSE(f.involved(birds[0]));
        CHECK(f.hp(f.player) == 24); // restored by the loss, not hit by the old battle's second hit
        CHECK(f.outcomes.empty());
    }

    TEST_CASE("start refuses a group if anyone in it can't battle, and changes nothing")
    {
        Fixture f;
        const std::vector<EntityID> birds = f.flock(3);
        const EntityID rock = f.registry.create(); // not a creature
        const EntityID ghost = f.registry.create(); // a creature without health
        f.registry.add<CreatureComponent>(ghost);
        const EntityID fainted = f.creature(kTile, 0.f, 10);
        f.setHP(fainted, 0);
        const EntityID gone = f.creature(kTile, 0.f, 10);
        f.registry.destroy(gone);

        auto refused = [&](const std::vector<EntityID> &opponents, BattleError expected)
        {
            CAPTURE(describe(expected));
            const Result<void, BattleError> result = f.startGroup(opponents, 1);
            REQUIRE_FALSE(result.ok());
            CHECK(result.error() == expected);
        };
        refused({}, BattleError::NoOpponent);
        refused({birds[0], f.player}, BattleError::SameEntity);
        refused({birds[0], birds[1], birds[0]}, BattleError::SameEntity);
        // The last one is checked too, though it would only wait in reserve.
        refused({birds[0], birds[1], rock}, BattleError::NotACreature);
        refused({birds[0], birds[1], ghost}, BattleError::NoHealth);
        refused({birds[0], birds[1], fainted}, BattleError::Dead);
        refused({birds[0], birds[1], gone}, BattleError::Dead);

        CHECK_FALSE(f.director->isRunning());
        CHECK(f.director->opponents().empty());
        for (EntityID id : {f.player, birds[0], birds[1]})
        {
            CHECK_FALSE(f.involved(id));
            CHECK(f.registry.get<VelocityComponent>(id)->vx == 3.f);
        }
        CHECK(TestEvents::drain<BattleStarted>(f.events).empty());
        CHECK(f.outcomes.empty());
        CHECK(f.startGroup(birds, 1).ok()); // nothing is left behind
    }

    TEST_CASE("setupAgainst names the target's swarm if it fights together, else the target alone (D132)")
    {
        Fixture f;
        const std::vector<EntityID> birds = f.flock(4); // each half a tile farther from the player
        const EntityID swarm = f.registry.create();
        SwarmComponent flock;
        flock.leader = birds[0];
        flock.members = {birds[3], birds[2], birds[1]};
        f.registry.add<SwarmComponent>(swarm, flock);
        for (EntityID id : birds)
            f.registry.add<SwarmMemberComponent>(id, swarm);

        const BattleSetup single = f.director->setupAgainst(f.player, birds[2]);
        CHECK(single.player == f.player);
        CHECK(single.opponents == std::vector<EntityID>{birds[2]});
        CHECK(single.atOnce == 1);

        f.registry.get<SwarmComponent>(swarm)->fightAtOnce = 2;
        const BattleSetup group = f.director->setupAgainst(f.player, birds[2]);
        CHECK(group.player == f.player);
        CHECK(group.opponents == std::vector<EntityID>{birds[2], birds[1], birds[3], birds[0]});
        CHECK(group.atOnce == 2);
        CHECK_FALSE(f.director->isRunning()); // it only asks

        REQUIRE(f.director->start(group, f.record()).ok());
        CHECK(f.rosterIds() == group.opponents);
        CHECK(f.fightingCount() == 2);
        CHECK(f.fights(birds[2]));
        CHECK(f.waits(birds[0])); // the leader comes last
    }

    TEST_CASE("setupAgainst a fainted member names it alone, and start refuses it as before")
    {
        Fixture f;
        const std::vector<EntityID> birds = f.flock(2);
        const EntityID swarm = f.registry.create();
        SwarmComponent flock;
        flock.members = birds;
        flock.fightAtOnce = 2;
        f.registry.add<SwarmComponent>(swarm, flock);
        for (EntityID id : birds)
            f.registry.add<SwarmMemberComponent>(id, swarm);
        f.setHP(birds[1], 0);

        const BattleSetup setup = f.director->setupAgainst(f.player, birds[1]);
        CHECK(setup.opponents == std::vector<EntityID>{birds[1]});
        const Result<void, BattleError> result = f.director->start(setup, f.record());
        REQUIRE_FALSE(result.ok());
        CHECK(result.error() == BattleError::Dead);
    }

    TEST_CASE("every built-in move motion type has a built-in handler")
    {
        const auto types = MotionRegistry::withBuiltinMotions().types();
        REQUIRE_FALSE(types.empty());
        CHECK(MoveRunner::withBuiltinMotions().missing(types) == std::vector<std::string>{});
    }
}

} // namespace pokemon_rpg
