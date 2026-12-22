// Tests for BattleDirector (pokemon_rpg/domain/battle/BattleDirector.h), driven
// directly: start and its refusals, the combatant components, the outcomes of
// update (D54, D56 Q2), onDone once, MapLoaded aborting without a callback,
// and resolveHits (B08, D51): damage by the formula, the facts it publishes
// and the hits it ignores. Several opponents (group_battle G02): the roster,
// the reserve, joining after a faint, and the end. Outside resolveHits a test
// ends a battle by setting a side's HealthComponent to 0. A battle with a venue
// (trainer_battle T01): its phases, and its calls to a stand-in stage
// (TestBattleStage). Species, types and moves come from fixtures/creatures/, a type
// that does nothing to normal ones and its move Lick from fixtures/immunity/, and Shove, a Tackle that
// pushes half a tile, from fixtures/knockback/.
#include <doctest/doctest.h>

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "TestAssets.h"
#include "TestBattleStage.h"
#include "TestEvents.h"
#include "engine/assets/AssetDatabase.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/SpriteFrameComponent.h"
#include "engine/ecs/components/VelocityComponent.h"
#include "engine/events/EventBus.h"
#include "engine/physics/SpatialIndex.h"
#include "engine/utility/Random.h"
#include "pokemon_rpg/content/metadata/MoveMetadata.h"
#include "pokemon_rpg/content/metadata/MoveMotions.h"
#include "pokemon_rpg/content/metadata/Species.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/domain/battle/BattleDirector.h"
#include "pokemon_rpg/domain/battle/DamageCalc.h"
#include "pokemon_rpg/domain/battle/IPlayerTeam.h"
#include "pokemon_rpg/domain/battle/MoveRunner.h"
#include "pokemon_rpg/domain/health/HealthService.h"
#include "pokemon_rpg/ecs/actor/ActionComponent.h"
#include "pokemon_rpg/ecs/actor/ActorAction.h"
#include "pokemon_rpg/ecs/actor/ActorIntentComponent.h"
#include "pokemon_rpg/ecs/battle/BattleAIComponent.h"
#include "pokemon_rpg/ecs/battle/BurstComponent.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"
#include "pokemon_rpg/ecs/battle/ConeComponent.h"
#include "pokemon_rpg/ecs/battle/CreatureComponent.h"
#include "pokemon_rpg/ecs/battle/HealthBarComponent.h"
#include "pokemon_rpg/ecs/battle/DashState.h"
#include "pokemon_rpg/ecs/battle/MoveHit.h"
#include "pokemon_rpg/ecs/graphics/FaintEffect.h"
#include "pokemon_rpg/ecs/graphics/HeadHeight.h"
#include "pokemon_rpg/ecs/graphics/OneShotEffect.h"
#include "pokemon_rpg/ecs/battle/MoveMotionSystem.h"
#include "pokemon_rpg/ecs/battle/MovesetComponent.h"
#include "pokemon_rpg/ecs/battle/ProjectileComponent.h"
#include "pokemon_rpg/ecs/battle/ReserveComponent.h"
#include "pokemon_rpg/ecs/battle/StatsComponent.h"
#include "pokemon_rpg/ecs/battle/TeamComponent.h"
#include "pokemon_rpg/ecs/battle/WaveComponent.h"
#include "pokemon_rpg/ecs/battle/WildComponent.h"
#include "pokemon_rpg/ecs/capture/ThrownBallComponent.h"
#include "pokemon_rpg/ecs/health/HealthComponent.h"
#include "pokemon_rpg/ecs/lifetime/LifetimeSystem.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"
#include "pokemon_rpg/ecs/movement/MovementStateComponent.h"
#include "pokemon_rpg/ecs/npc/SwarmComponent.h"
#include "pokemon_rpg/events/BattleEvents.h"
#include "pokemon_rpg/events/WorldEvents.h"
#include "pokemon_rpg/world/INavigationQuery.h"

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
using engine::SpatialIndex;
using engine::Subscription;
using engine::Vec2f;
using engine::VelocityComponent;
using engine::Volume;
using engine::kUnbounded;

namespace
{
    constexpr float kTile = 64.f;
    constexpr float kStep = 1.f / 60.f;

    GameConfig config()
    {
        GameConfig c;
        c.tileSize = kTile;
        c.battle.ending = 0.f; // a battle ends with the last faint, but in the tests of the Ending
        return c; // battle.fleeDistance: 6 tiles
    }

    // `id`'s dash, or nullptr when it isn't dashing.
    const DashState *dashOf(const Registry &registry, EntityID id)
    {
        return ActorAction::motion<DashState>(registry.get<ActionComponent>(id));
    }
    bool dashing(const Registry &registry, EntityID id) { return dashOf(registry, id) != nullptr; }

    // `id` gets a sprite, so it is seen fainting (FaintEffect).
    void draw(Registry &registry, EntityID id)
    {
        registry.add<engine::SpriteAssetComponent>(id, "no_set", engine::RenderLayer::Characters);
        registry.add<engine::SpriteFrameComponent>(id, "still", "still.png", engine::IntRect{{0, 0}, {16, 16}}, 16);
    }

    // A team in which `left` more can come in, each with 24 HP; what the director asked for.
    struct TestPlayerTeam final : IPlayerTeam
    {
        explicit TestPlayerTeam(Registry &r) : registry(r) {}
        bool canSendOut(EntityID) const override { return left > 0; }
        std::optional<engine::AssetHandle<Species>> sendOut(EntityID player) override
        {
            if (left == 0)
                return std::nullopt;
            --left;
            another = true;
            registry.get<HealthComponent>(player)->currentHP = 24;
            calls.emplace_back("sendOut");
            return engine::AssetHandle<Species>{};
        }
        std::optional<engine::AssetHandle<Species>> switchTo(EntityID player, std::size_t) override { return sendOut(player); }
        bool isAnotherOut() const override { return another; }
        void recover(EntityID, bool lost) override { calls.emplace_back(lost ? "heal" : "stand up"); }
        void backInOrder(EntityID) override
        {
            another = false;
            calls.emplace_back("back");
        }
        Registry &registry; // the fixture's, declared before this
        int left = 1;
        bool another = false;
        std::vector<std::string> calls;
    };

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
        std::unique_ptr<AssetDatabase> assets = TestAssets::makeAssets({"creatures", "immunity", "knockback"});
        Random random{1};
        Registry registry;
        EventBus events;
        HealthService health{registry};
        TestBattleStage stage; // only a battle with a venue calls it
        std::unique_ptr<BattleDirector> director =
            std::make_unique<BattleDirector>(registry, health, *assets, events, random, cfg, stage);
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
        // `id`'s cooldown of one slot (D174), the first one mostly.
        float &cooldownOf(EntityID id, std::size_t slot = 0) { return registry.get<CombatantComponent>(id)->cooldowns[slot]; }
        void setCooldown(EntityID id, float seconds) // of every slot
        {
            registry.get<CombatantComponent>(id)->cooldowns.fill(seconds);
        }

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

        // What pushes `id` (D240).
        Vec2f pushOf(EntityID id) const { return ActorAction::pushOf(registry.get<ActionComponent>(id)); }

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

    using Calls = std::vector<std::string>;

    // Battles with a venue, in steps of 1/8 s (exact in binary): the Intro and
    // the Outro take 4, black after 2, and a SendOut 4.
    struct VenueFixture : Fixture
    {
        BattleVenue venue{BattleArea::rectangle({{-200.f, -150.f}, {600.f, 300.f}}), {-50.f, 10.f}, {250.f, 10.f}};
        GroupFacts facts{events};

        VenueFixture()
        {
            cfg.battle.fade = 0.25f;
            cfg.battle.sendOut = 0.5f;
        }

        BattleSetup venueSetup(std::vector<EntityID> opponents) const
        {
            BattleSetup setup{player, std::move(opponents)};
            setup.venue = venue;
            return setup;
        }

        // `steps` steps of the director alone, each with its events delivered after it.
        void pass(int steps)
        {
            events.dispatch();
            for (int i = 0; i < steps; ++i)
            {
                director->update(0.125f);
                events.dispatch();
            }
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
        CHECK(f.cooldownOf(f.player) == 0.f);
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
        const PositionComponent stood = *f.registry.get<PositionComponent>(f.wild);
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
        CHECK_FALSE(defeated[0].leader);
        CHECK(defeated[0].position == std::optional<Vec2f>{Vec2f{stood.x, stood.y}}); // where its drop lies (BS07)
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
        CHECK_FALSE(defeated[0].team);

        CHECK(f.outcomes == std::vector<BattleOutcome>{BattleOutcome::Won});
        REQUIRE(f.registry.alive(tame));
        CHECK_FALSE(f.isCombatant(tame));
        CHECK(f.registry.get<HealthComponent>(tame)->currentHP == 0);
    }

    TEST_CASE("a wild opponent that faints leaves a picture behind, where its dash began, and the battle ends once it is gone (D176, D186)")
    {
        Fixture f;
        f.readyToFight();
        draw(f.registry, f.wild);
        MovesetComponent &moves = f.registry.add<MovesetComponent>(f.wild);
        moves.slots[0] = f.assets->handle<MoveMetadata>("tackle");
        moves.count = 1;
        f.startWild();
        REQUIRE(f.director->useMove(f.wild, 0, Vec2f{0.f, 0.f}).ok());
        for (int i = 0; i < 60 && f.registry.get<PositionComponent>(f.wild)->x == 2 * kTile; ++i)
            MoveMotionSystem::update(f.registry, f.navigation, f.spatial, f.hits, kStep);
        REQUIRE(f.registry.get<PositionComponent>(f.wild)->x != 2 * kTile);

        f.setHP(f.wild, 0);
        f.director->update(kStep);
        CHECK_FALSE(f.registry.alive(f.wild));
        CHECK(f.director->phase() == BattlePhase::Ending);
        const std::vector<EntityID> pictures = f.registry.collect<FaintComponent>();
        REQUIRE(pictures.size() == 1);
        CHECK(f.registry.get<PositionComponent>(pictures[0])->x == 2 * kTile);

        f.director->update(10.f); // however long: the picture is still there
        CHECK(f.director->phase() == BattlePhase::Ending);
        CHECK(f.outcomes.empty());
        LifetimeSystem::update(f.registry, FaintEffect::seconds(f.cfg.battle) + kStep);
        REQUIRE(f.registry.collect<FaintComponent>().empty());
        f.director->update(kStep);
        CHECK_FALSE(f.director->isRunning());
        CHECK(f.outcomes == std::vector<BattleOutcome>{BattleOutcome::Won});
        CHECK(TestEvents::drain<BattleEnded>(f.events).size() == 1);
    }

    TEST_CASE("one that stays in the world when it is beaten leaves no picture")
    {
        Fixture f;
        f.registry.remove<WildComponent>(f.wild);
        draw(f.registry, f.wild);
        f.startWild();
        f.setHP(f.wild, 0);
        f.director->update(kStep);
        CHECK(f.registry.alive(f.wild));
        CHECK(f.registry.collect<FaintComponent>().empty());
        CHECK(f.outcomes == std::vector<BattleOutcome>{BattleOutcome::Won}); // nothing to wait for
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

    TEST_CASE("the player farther than the flee distance (6 tiles): Fled - at the distance the battle goes on")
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
        f.cooldownOf(f.player) = 0.5f;
        f.cooldownOf(f.wild) = 0.1f;

        f.director->update(0.25f);
        CHECK(f.cooldownOf(f.player) == doctest::Approx(0.25f));
        CHECK(f.cooldownOf(f.wild) == 0.f);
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
            CHECK(e.amount > 1);
            CHECK(e.hpLost == 1); // all it had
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
        CHECK(damaged[0].hpLost == dealt);
        CHECK(damaged[0].hpMax == f.registry.get<HealthComponent>(f.wild)->maxHP);
        CHECK(damaged[0].effectiveness == 1.f);
        CHECK(damaged[0].position == Vec2f{2 * kTile, 0.f});
        CHECK(damaged[0].used == f.assets->handle<MoveMetadata>("tackle"));
        CHECK(damaged[0].middle == bodyMiddle(f.registry, f.wild));
        CHECK(damaged[0].head == drawnHeadHeight(f.registry, f.wild));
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

    TEST_CASE("without a battle hits are dropped - after the hit that ends one, the rest of the step's hits are too")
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
        CHECK(f.cooldownOf(f.player) == doctest::Approx(0.8f)); // Tackle's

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
        CHECK(f.cooldownOf(f.player) == 0.f);

        REQUIRE(f.director->useMove(f.player, 0, {2 * kTile, -8.f}).ok());
        CHECK(f.director->useMove(f.player, 0, {2 * kTile, -8.f}).error() == BattleError::Busy);
        for (int i = 0; i < 120 && dashing(f.registry, f.player); ++i)
            f.step();
        REQUIRE_FALSE(dashing(f.registry, f.player));
        REQUIRE(f.cooldownOf(f.player) > 0.f); // the dash is shorter than 0.8 s
        CHECK(f.director->useMove(f.player, 0, {2 * kTile, -8.f}).error() == BattleError::OnCooldown);

        while (f.cooldownOf(f.player) > 0.f)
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
        CHECK(f.cooldownOf(f.player) == 0.f); // unchanged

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

    TEST_CASE("a dash with a reach and a windup starts in Windup, its reach in world px - the runner adds nothing")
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
        CHECK(f.cooldownOf(f.player) == 0.f);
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

    TEST_CASE("a move with a knockback pushes its target away from the attacker, that far in the time it is hurt (D240)")
    {
        Fixture f;
        f.readyToFight();
        *f.registry.get<PositionComponent>(f.wild) = PositionComponent{60.f, 80.f}; // 100 px away
        f.startWild();
        const float speed = 0.5f * kTile / f.cfg.battle.hurtTime; // px/s
        std::vector<MoveHit> hits{f.hit(f.player, f.wild, "shove")};
        f.director->resolveHits(hits);
        CHECK(f.pushOf(f.wild).x == doctest::Approx(0.6f * speed));
        CHECK(f.pushOf(f.wild).y == doctest::Approx(0.8f * speed));
        CHECK(f.pushOf(f.player) == Vec2f{0.f, 0.f});
        CHECK(f.registry.get<VelocityComponent>(f.wild)->vx == 0.f);

        hits = {f.hit(f.wild, f.player, "shove")}; // the opponent's too
        f.director->resolveHits(hits);
        CHECK(f.pushOf(f.player).x == doctest::Approx(-0.6f * speed));

        hits = {f.hit(f.player, f.wild)}; // a Tackle here has none: it replaces the push
        f.director->resolveHits(hits);
        REQUIRE(ActorAction::isHurt(f.registry.get<ActionComponent>(f.wild)));
        CHECK(f.pushOf(f.wild) == Vec2f{0.f, 0.f});
    }

    TEST_CASE("the push goes from middle to middle, not from feet to feet")
    {
        Fixture f;
        f.readyToFight();
        f.registry.get<CollisionComponent>(f.wild)->height = 48.f; // its middle is 16 px higher than the player's
        f.startWild();
        std::vector<MoveHit> hits{f.hit(f.player, f.wild, "shove")};
        f.director->resolveHits(hits);
        CHECK(f.pushOf(f.wild).x > 0.f);
        CHECK(f.pushOf(f.wild).y == doctest::Approx(f.pushOf(f.wild).x * -16.f / 128.f));
    }

    TEST_CASE("nobody is pushed by one at the same place, or by a move without effect")
    {
        Fixture f;
        f.readyToFight();
        f.startWild();
        MoveHit nothing = f.hit(f.player, f.wild, "shove");
        nothing.noEffect = NoEffectReason::Flying;
        std::vector<MoveHit> hits{nothing};
        f.director->resolveHits(hits);
        CHECK(f.pushOf(f.wild) == Vec2f{0.f, 0.f});

        *f.registry.get<PositionComponent>(f.wild) = *f.registry.get<PositionComponent>(f.player);
        hits = {f.hit(f.player, f.wild, "shove")};
        f.director->resolveHits(hits);
        REQUIRE(ActorAction::isHurt(f.registry.get<ActionComponent>(f.wild)));
        CHECK(f.pushOf(f.wild) == Vec2f{0.f, 0.f});
    }

    TEST_CASE("a trade pushes both from where they stood at the hit, whichever comes first (D106, D240)")
    {
        for (const bool playerFirst : {true, false})
        {
            CAPTURE(playerFirst);
            Fixture f;
            f.readyToFight();
            f.startWild();
            REQUIRE(f.director->useMove(f.player, 0, {0.f, 100.f}).ok());
            f.step();
            f.step();
            const Vec2f to{2.f * kTile, -f.registry.get<PositionComponent>(f.player)->y}; // from the player to the wild one
            REQUIRE(to.y < 0.f);
            std::vector<MoveHit> hits{f.hit(f.player, f.wild, "shove"), f.hit(f.wild, f.player, "shove")};
            if (!playerFirst)
                std::swap(hits[0], hits[1]);
            f.director->resolveHits(hits);

            CHECK(f.registry.get<PositionComponent>(f.player)->y == 0.f); // back at its origin
            CHECK(f.pushOf(f.wild).x > 0.f);
            CHECK(f.pushOf(f.wild).y == doctest::Approx(f.pushOf(f.wild).x * to.y / to.x));
            CHECK(f.pushOf(f.player).x == doctest::Approx(-f.pushOf(f.wild).x));
            CHECK(f.pushOf(f.player).y == doctest::Approx(-f.pushOf(f.wild).y));
        }
    }

    TEST_CASE("a push ends with the battle: in the step it is decided, not after its Ending (D240)")
    {
        Fixture f;
        f.cfg.battle.ending = 0.5f;
        f.readyToFight();
        f.startWild();
        f.setHP(f.wild, 1);
        std::vector<MoveHit> hits{f.hit(f.wild, f.player, "shove"), f.hit(f.player, f.wild, "shove")};
        f.director->resolveHits(hits);
        REQUIRE(f.director->phase() == BattlePhase::Ending);
        CHECK_FALSE(ActorAction::isHurt(f.registry.get<ActionComponent>(f.player)));
        CHECK(f.pushOf(f.player) == Vec2f{0.f, 0.f});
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
        REQUIRE(f.cooldownOf(f.player) > 0.f);
        std::vector<MoveHit> hits{f.hit(f.wild, f.player)};
        f.director->resolveHits(hits);
        CHECK_FALSE(dashing(f.registry, f.player));
        CHECK(ActorAction::isHurt(f.registry.get<ActionComponent>(f.player)));
        CHECK(f.registry.get<PositionComponent>(f.player)->x == 0.f);
        CHECK(f.registry.get<PositionComponent>(f.player)->y == 0.f);
        CHECK(f.cooldownOf(f.player) == 0.f);
    }

    TEST_CASE("each move has its own cooldown: another one can follow at once, and a hit gives back only the one it cut (D174)")
    {
        Fixture f;
        f.readyToFight();
        auto &moves = *f.registry.get<MovesetComponent>(f.player);
        moves.slots[1] = moves.slots[0]; // the same move twice: what counts is the slot
        moves.count = 2;
        f.startWild();
        REQUIRE(f.director->useMove(f.player, 0, {0.f, 100.f}).ok());
        for (int i = 0; i < 120 && dashing(f.registry, f.player); ++i)
            f.step();
        REQUIRE_FALSE(dashing(f.registry, f.player));
        const float left = f.cooldownOf(f.player, 0);
        REQUIRE(left > 0.f);
        CHECK(f.cooldownOf(f.player, 1) == 0.f);
        CHECK(f.director->useMove(f.player, 0, {0.f, 100.f}).error() == BattleError::OnCooldown);
        REQUIRE(f.director->useMove(f.player, 1, {0.f, 100.f}).ok());
        CHECK(f.cooldownOf(f.player, 1) == doctest::Approx(0.8f));

        std::vector<MoveHit> hits{f.hit(f.wild, f.player)};
        f.director->resolveHits(hits);
        CHECK(f.cooldownOf(f.player, 1) == 0.f);
        CHECK(f.cooldownOf(f.player, 0) == left);
    }

    TEST_CASE("a hit on a side using no move leaves its cooldown alone")
    {
        Fixture f;
        f.readyToFight();
        f.startWild();
        f.setCooldown(f.player, 0.5f);
        std::vector<MoveHit> hits{f.hit(f.wild, f.player)};
        f.director->resolveHits(hits);
        CHECK(f.cooldownOf(f.player) == doctest::Approx(0.5f));
    }

    TEST_CASE("a move without effect, by type or on a flyer, is a fact of its own: no HP lost, nobody hurt, the target's dash goes on (D193)")
    {
        for (const NoEffectReason reason : {NoEffectReason::Type, NoEffectReason::Flying})
        {
            CAPTURE(static_cast<int>(reason));
            Fixture f;
            f.readyToFight();
            f.arm(f.player, "charmander", 5, StatsComponent{10, 10, 10, 10, 10, {}}); // partly normal
            f.startWild();
            REQUIRE(f.director->useMove(f.player, 0, {0.f, 100.f}).ok()); // away from the wild one
            f.step();
            f.step();
            REQUIRE(dashing(f.registry, f.player));
            f.events.dispatch();
            const float cooldown = f.cooldownOf(f.player);
            const PositionComponent at = *f.registry.get<PositionComponent>(f.player);

            int damaged = 0;
            Subscription sub = f.events.subscribe<CombatantDamaged>([&](const CombatantDamaged &) { ++damaged; });
            MoveHit hit = f.hit(f.wild, f.player, reason == NoEffectReason::Type ? "lick" : "tackle");
            if (reason == NoEffectReason::Flying)
                hit.noEffect = reason;
            std::vector<MoveHit> hits{hit};
            f.director->resolveHits(hits);

            CHECK(hits.empty());
            CHECK(f.hp(f.player) == 24);
            CHECK(dashing(f.registry, f.player));
            CHECK_FALSE(ActorAction::isHurt(f.registry.get<ActionComponent>(f.player)));
            CHECK(f.cooldownOf(f.player) == cooldown);
            const std::vector<MoveHadNoEffect> facts = TestEvents::drain<MoveHadNoEffect>(f.events);
            CHECK(damaged == 0);
            REQUIRE(facts.size() == 1);
            CHECK(facts[0].attacker == f.wild);
            CHECK(facts[0].target == f.player);
            CHECK(facts[0].used == hit.move);
            CHECK(facts[0].reason == reason);
            CHECK(facts[0].position == Vec2f{at.x, at.y});
            CHECK(facts[0].head == drawnHeadHeight(f.registry, f.player));
        }
    }

    TEST_CASE("a move without effect on one's own side, on a bystander or on one out of HP isn't reported (D193)")
    {
        Fixture f;
        f.readyToFight();
        const EntityID bystander = f.creature(kTile, 0.f, 20);
        f.startWild();
        f.setHP(f.wild, 0);
        std::vector<MoveHit> hits{f.hit(f.player, f.player), f.hit(f.player, bystander), f.hit(f.player, f.wild)};
        for (MoveHit &hit : hits)
            hit.noEffect = NoEffectReason::Flying;
        f.director->resolveHits(hits);
        CHECK(TestEvents::drain<MoveHadNoEffect>(f.events).empty());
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
        CHECK(f.cooldownOf(f.player) == 0.f);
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
        CHECK(f.cooldownOf(f.player) == doctest::Approx(0.8f));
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

    TEST_CASE("an attack without a slot repeats the last move that started, slot 0 until one has")
    {
        Fixture f;
        f.readyToFight();
        MovesetComponent &moves = *f.registry.get<MovesetComponent>(f.player);
        moves.slots[1] = moves.slots[0];
        moves.count = 2;
        f.startWild();
        const auto press = [&f](std::optional<std::size_t> slot)
        {
            if (auto *action = f.registry.get<ActionComponent>(f.player))
                ActorAction::finish(*action);
            f.setCooldown(f.player, 0.f);
            f.attackOf(f.player) = AttackRequest{slot, {2 * kTile, -8.f}};
            f.director->update(kStep);
            return f.registry.get<MovesetComponent>(f.player)->lastUsed;
        };
        CHECK(press(std::nullopt) == 0);
        CHECK(dashing(f.registry, f.player));
        CHECK(press(1) == 1);
        CHECK(press(3) == 1); // an empty slot: refused, so not the last used
        CHECK(press(std::nullopt) == 1);
        CHECK(dashing(f.registry, f.player));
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
        CHECK(f.cooldownOf(f.player) == 0.f);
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
        CHECK(f.cooldownOf(f.player) == doctest::Approx(0.8f));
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

        while (f.cooldownOf(f.player) > 0.f)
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

    TEST_CASE("start gives the opponent's AI its moves, with their slots and reach in world px, and whether it aims ahead")
    {
        Fixture f;
        MovesetComponent &moves = f.registry.add<MovesetComponent>(f.wild);
        moves.slots[0] = f.assets->handle<MoveMetadata>("tackle"); // the fixture's: a dash of 3 tiles
        moves.slots[1] = f.assets->handle<MoveMetadata>("ember"); // one of 1.5 tiles
        moves.count = 2;
        f.startWild();
        const auto *ai = f.registry.get<BattleAIComponent>(f.wild);
        REQUIRE(ai != nullptr);
        REQUIRE(ai->moves.size() == 2);
        CHECK(ai->moves[0].slot == 0);
        CHECK(ai->moves[0].range == doctest::Approx(3 * kTile));
        CHECK(ai->moves[1].slot == 1);
        CHECK(ai->moves[1].range == doctest::Approx(1.5f * kTile));
        CHECK(std::holds_alternative<AIWaiting>(ai->state)); // it draws its move on its first turn
        CHECK(ai->moves[0].weight == f.cfg.battle.slotWeights[0]); // game.json's (D175)
        CHECK(ai->moves[1].weight == f.cfg.battle.slotWeights[1]);
        CHECK_FALSE(ai->aimsAhead); // it is level 1

        {
            Fixture own; // a creature's own odds
            MovesetComponent &known = own.registry.add<MovesetComponent>(own.wild);
            known.slots[0] = known.slots[1] = own.assets->handle<MoveMetadata>("tackle");
            known.count = 2;
            known.weights = {5, 95, 0, 0};
            own.startWild();
            const auto *brain = own.registry.get<BattleAIComponent>(own.wild);
            REQUIRE(brain->moves.size() == 2);
            CHECK(brain->moves[0].weight == 5);
            CHECK(brain->moves[1].weight == 95);
        }

        for (const int level : {6, 7})
        {
            CAPTURE(level);
            Fixture g;
            REQUIRE(g.cfg.battle.aimAheadLevel == 7);
            g.registry.get<CreatureComponent>(g.wild)->level = level;
            g.startWild();
            CHECK(g.registry.get<BattleAIComponent>(g.wild)->aimsAhead == (level == 7));
        }
    }

    TEST_CASE("an opponent with no move has none for its AI either")
    {
        Fixture f;
        f.startWild(); // no MovesetComponent
        const auto *ai = f.registry.get<BattleAIComponent>(f.wild);
        REQUIRE(ai != nullptr);
        CHECK(ai->moves.empty());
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

    TEST_CASE("a battle given a venue stays in its area, whatever the player does, and the next one without goes with the player (D141)")
    {
        VenueFixture f;
        const engine::FloatRect field{{-100.f, -50.f}, {400.f, 200.f}};
        BattleSetup setup{f.player, {f.wild}};
        setup.venue = BattleVenue{BattleArea::rectangle(field), {}, {}};
        REQUIRE(f.director->start(setup, f.record()).ok());
        f.pass(4); // the Intro
        f.registry.get<PositionComponent>(f.player)->x = 60.f;
        f.director->update(kStep);
        REQUIRE(f.director->isRunning());
        REQUIRE(f.director->area().has_value());
        CHECK(f.director->area()->shape == BattleArea::Shape::Rectangle);
        CHECK(f.director->area()->bounds() == field);

        f.setHP(f.player, 0);
        f.pass(5); // Lost, then the Outro: the wild one stays, the player's HP is back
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

    TEST_CASE("with room for everyone all fight - one at a time is the default, and 0 counts as 1")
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

    TEST_CASE("an opponent that faints leaves and the next reserve joins in the same step, its AI with its moves")
    {
        Fixture f;
        const std::vector<EntityID> birds = f.flock(5);
        REQUIRE(f.startGroup(birds, 3).ok());
        GroupFacts facts(f.events);
        auto *circler = f.registry.get<BattleAIComponent>(birds[3]); // as if it had circled for a while
        circler->side = -1.f;
        circler->circling = true;
        circler->state = AIWaiting{9.f};
        circler->aimsAhead = true;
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
        REQUIRE(joined.moves.size() == 1);
        CHECK(joined.moves[0].range == doctest::Approx(3 * kTile));
        CHECK(joined.aimsAhead);
        CHECK(joined.order == 3);
        REQUIRE(std::holds_alternative<AIWaiting>(joined.state)); // it waits for its turn from now on
        CHECK(std::get<AIWaiting>(joined.state).time == 0.f);
        CHECK_FALSE(joined.circling);
        CHECK(f.cooldownOf(birds[3]) == 0.f);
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

    TEST_CASE("Fled when every fighting opponent is beyond the flee distance - a near reserve doesn't count")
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

    TEST_CASE("an opponent destroyed by other code is replaced and not reported - the last one aborts the battle")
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
        CHECK(f.cooldownOf(birds[0]) == doctest::Approx(0.25f));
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

    TEST_CASE("onDone may start the next battle with the survivors - the rest of the step's hits don't reach it")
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

    TEST_CASE("setupAgainst a leader: its team from the stage, one at a time, in its field, with no fleeing (D157)")
    {
        Fixture f;
        const EntityID leader = f.creature(-100.f, 90.f, 19);
        const EntityID member = f.creature(0.f, 0.f, 12);
        f.registry.add<TeamComponent>(leader).field = {{0.f, 0.f}, {400.f, 200.f}};
        f.stage.party = {leader, member};

        const BattleSetup setup = f.director->setupAgainst(f.player, leader);
        CHECK(f.stage.calls == Calls{"makeParty"});
        CHECK(setup.player == f.player);
        CHECK(setup.opponents == std::vector<EntityID>{leader, member});
        CHECK(setup.atOnce == 1);
        CHECK_FALSE(setup.canFlee);
        CHECK(setup.team);
        REQUIRE(setup.venue.has_value());
        CHECK(setup.venue->area.shape == BattleArea::Shape::Rectangle);
        CHECK(setup.venue->area.bounds() == f.registry.get<TeamComponent>(leader)->field);
        CHECK(setup.venue->opponentPlace == Vec2f{100.f, 100.f}); // the leader's side
        CHECK(setup.venue->playerPlace == Vec2f{300.f, 100.f});
        CHECK_FALSE(f.director->isRunning()); // it only asks

        REQUIRE(f.director->start(setup, f.record()).ok());
        CHECK(f.director->phase() == BattlePhase::Intro);
        CHECK(f.fights(leader)); // first (D157)
        CHECK(f.waits(member));

        // One that leads nobody: as ever, without the stage.
        const BattleSetup single = f.director->setupAgainst(f.player, f.wild);
        CHECK_FALSE(single.team);
        CHECK(single.canFlee);
        CHECK_FALSE(single.venue.has_value());
        CHECK(f.stage.calls == Calls{"makeParty"});
    }

    // --- a battle with a venue: its phases and the stage (trainer_battle T01, D146, D147) ---

    TEST_CASE("won with a venue: Intro, Fighting, SendOut, Fighting, Outro, with each call to the stage at its time")
    {
        VenueFixture f;
        const EntityID first = f.wild;
        const EntityID second = f.creature(3 * kTile, 0.f, 19);
        f.registry.remove<WildComponent>(first); // kept when beaten
        REQUIRE(f.director->start(f.venueSetup({first, second}), f.record()).ok());

        CHECK(f.director->isRunning());
        CHECK(f.director->phase() == BattlePhase::Intro);
        CHECK(f.director->phaseProgress() == 0.f);
        CHECK(f.fights(first));
        CHECK(f.waits(second));
        CHECK_FALSE(f.director->area().has_value()); // not before enter
        f.pass(1);
        CHECK(f.director->phaseProgress() == 0.25f);
        CHECK(f.stage.calls.empty());

        f.pass(1); // black
        CHECK(f.stage.calls == Calls{"enter"});
        REQUIRE(f.stage.entered.has_value());
        CHECK(f.stage.entered->player == f.player);
        CHECK(f.stage.entered->opponents == std::vector<EntityID>{first, second});
        REQUIRE(f.stage.entered->venue.has_value());
        CHECK(f.stage.entered->venue->playerPlace == f.venue.playerPlace);
        CHECK(f.director->phase() == BattlePhase::Intro);
        CHECK(f.director->phaseProgress() == 0.5f);
        REQUIRE(f.director->area().has_value());
        CHECK(f.director->area()->bounds() == f.venue.area.bounds());
        f.pass(1);
        CHECK(f.director->phase() == BattlePhase::Intro);
        f.pass(1);
        CHECK(f.director->phase() == BattlePhase::Fighting);
        CHECK(f.director->phaseProgress() == 0.f);
        f.pass(8); // however long
        CHECK(f.director->phase() == BattlePhase::Fighting);
        CHECK(f.director->phaseProgress() == 0.f);

        f.setHP(first, 0);
        f.pass(1);
        CHECK(f.director->phase() == BattlePhase::SendOut);
        CHECK(f.director->phaseProgress() == 0.f);
        CHECK_FALSE(f.involved(first));
        CHECK(f.waits(second)); // not at once, as in the open world
        CHECK(f.director->area().has_value());
        f.pass(3);
        CHECK(f.director->phase() == BattlePhase::SendOut);
        CHECK(f.director->phaseProgress() == 0.75f);
        CHECK(f.stage.broughtIn.empty());
        f.pass(1);
        CHECK(f.director->phase() == BattlePhase::Fighting);
        REQUIRE(f.stage.broughtIn.size() == 1);
        CHECK(f.stage.broughtIn[0].first == second);
        CHECK(f.stage.broughtIn[0].second == f.venue.opponentPlace);
        CHECK(f.fights(second));

        f.setHP(second, 0);
        f.pass(1);
        CHECK(f.director->phase() == BattlePhase::Outro);
        CHECK(f.director->isRunning());
        CHECK(f.director->area().has_value());
        f.pass(1);
        CHECK(f.stage.calls == Calls{"enter", "takeOut", "bringIn", "takeOut"});
        CHECK(f.stage.takenOut == std::vector<EntityID>{first, second});
        f.pass(1); // black
        CHECK(f.stage.calls == Calls{"enter", "takeOut", "bringIn", "takeOut", "leave"});
        CHECK(f.director->phaseProgress() == 0.5f);
        CHECK_FALSE(f.director->area().has_value());
        CHECK_FALSE(f.isCombatant(f.player));
        CHECK(f.director->opponents().empty());
        CHECK(f.director->isRunning()); // the script waits for the fade
        CHECK(f.facts.ended.empty());
        CHECK(f.outcomes.empty());
        f.pass(2);
        CHECK(f.director->phase() == BattlePhase::None);
        CHECK_FALSE(f.director->isRunning());
        CHECK(f.facts.ended == std::vector<BattleOutcome>{BattleOutcome::Won});
        CHECK(f.outcomes == std::vector<BattleOutcome>{BattleOutcome::Won});
        CHECK(f.facts.defeated == std::vector<EntityID>{first, second});

        f.pass(8);
        CHECK(f.stage.calls == Calls{"enter", "takeOut", "bringIn", "takeOut", "leave"}); // nothing more
        CHECK(f.outcomes.size() == 1);
    }

    TEST_CASE("with a venue the last one is seen fainting before the fade begins - the next one doesn't wait (D177, D186)")
    {
        VenueFixture f;
        const EntityID second = f.creature(3 * kTile, 0.f, 19);
        draw(f.registry, f.wild);
        draw(f.registry, second);
        REQUIRE(f.director->start(f.venueSetup({f.wild, second}), f.record()).ok());
        f.pass(4);
        f.setHP(f.wild, 0);
        f.pass(1);
        REQUIRE(f.director->phase() == BattlePhase::SendOut);
        CHECK(f.registry.collect<FaintComponent>().size() == 1);
        f.pass(4); // battle.sendOut
        REQUIRE(f.director->phase() == BattlePhase::Fighting);

        f.setHP(second, 0);
        f.pass(1);
        CHECK(f.registry.collect<FaintComponent>().size() == 2); // nothing ends them here
        CHECK(f.director->phase() == BattlePhase::Ending);
        CHECK(f.facts.defeated == std::vector<EntityID>{f.wild, second}); // at once
        f.pass(8);
        CHECK(f.director->phase() == BattlePhase::Ending);
        CHECK(f.director->atVenue());
        LifetimeSystem::update(f.registry, 10.f);
        f.pass(1);
        CHECK(f.director->phase() == BattlePhase::Outro);
        CHECK(f.director->phaseProgress() == 0.f);
        f.pass(1);
        CHECK(f.director->phaseProgress() == 0.25f);
        CHECK(f.stage.calls == Calls{"enter", "takeOut", "bringIn", "takeOut"});
        f.pass(1); // black
        CHECK(f.stage.calls.back() == "leave");
        CHECK(f.outcomes.empty());
        f.pass(2);
        CHECK(f.outcomes == std::vector<BattleOutcome>{BattleOutcome::Won});
    }

    TEST_CASE("OpponentSentOut for each who joins in SendOut, not for those who fight from the start - atVenue from enter to leave")
    {
        VenueFixture f;
        std::vector<OpponentSentOut> sent;
        const Subscription sub =
            f.events.subscribe<OpponentSentOut>([&sent](const OpponentSentOut &e) { sent.push_back(e); });
        const std::vector<EntityID> team = f.flock(4);
        BattleSetup setup = f.venueSetup(team);
        setup.atOnce = 2;
        REQUIRE(f.director->start(setup, f.record()).ok());
        f.pass(1);
        CHECK_FALSE(f.director->atVenue());
        f.pass(1); // black
        CHECK(f.director->atVenue());
        f.pass(2);
        REQUIRE(f.director->phase() == BattlePhase::Fighting);

        f.setHP(team[0], 0);
        f.setHP(team[1], 0);
        f.pass(4);
        REQUIRE(f.director->phase() == BattlePhase::SendOut);
        CHECK(sent.empty());
        f.pass(1);
        REQUIRE(f.director->phase() == BattlePhase::Fighting);
        REQUIRE(sent.size() == 2);
        for (std::size_t i = 0; i < sent.size(); ++i)
        {
            CAPTURE(i);
            CHECK(sent[i].player == f.player);
            CHECK(sent[i].opponent == team[i + 2]);
            CHECK(sent[i].species == f.assets->handle<Species>("charmander"));
        }

        f.setHP(team[2], 0);
        f.setHP(team[3], 0);
        f.pass(1);
        REQUIRE(f.director->phase() == BattlePhase::Outro);
        CHECK(f.director->atVenue());
        f.pass(2); // black
        CHECK_FALSE(f.director->atVenue());
        f.pass(2);
        CHECK_FALSE(f.director->isRunning());
        CHECK(sent.size() == 2);
    }

    TEST_CASE("in the open world a reserve joins without OpponentSentOut, and the battle is at no venue")
    {
        VenueFixture f;
        int sent = 0;
        const Subscription sub = f.events.subscribe<OpponentSentOut>([&sent](const OpponentSentOut &) { ++sent; });
        const std::vector<EntityID> birds = f.flock(2);
        REQUIRE(f.startGroup(birds, 1).ok());
        f.pass(1);
        CHECK(f.director->area().has_value());
        CHECK_FALSE(f.director->atVenue());
        f.setHP(birds[0], 0);
        f.pass(1);
        CHECK(f.fights(birds[1]));
        CHECK(sent == 0);
    }

    TEST_CASE("a beaten opponent is taken out in that step, released and back from its dash, before a wild one is destroyed")
    {
        VenueFixture f;
        f.readyToFight(); // the wild one is the first
        const EntityID second = f.creature(3 * kTile, 0.f, 19);
        MovesetComponent &moves = f.registry.add<MovesetComponent>(f.wild);
        moves.slots[0] = f.assets->handle<MoveMetadata>("tackle");
        moves.count = 1;
        BattleSetup setup = f.venueSetup({f.wild, second});
        setup.team = true;
        f.registry.add<TeamComponent>(second); // it leads them, though it comes second here
        REQUIRE(f.director->start(setup, f.record()).ok());
        f.pass(4);
        REQUIRE(f.director->phase() == BattlePhase::Fighting);
        const PositionComponent stood = *f.registry.get<PositionComponent>(f.wild);

        REQUIRE(f.director->useMove(f.wild, 0, {2 * kTile, -100.f}).ok()); // away from the player
        const auto y = [&] { return f.registry.get<PositionComponent>(f.wild)->y; };
        for (int i = 0; i < 120 && y() == 0.f; ++i)
            f.step();
        REQUIRE(y() < 0.f);
        bool released = false;
        f.stage.onCall = [&] { released = !f.involved(f.wild) && !dashing(f.registry, f.wild) && y() == 0.f; };
        f.setHP(f.wild, 0);
        f.director->update(kStep);
        CHECK(f.stage.takenOut == std::vector<EntityID>{f.wild}); // not only when the next one comes
        CHECK(released);
        CHECK_FALSE(f.registry.alive(f.wild));
        CHECK(f.director->phase() == BattlePhase::SendOut);

        f.stage.onCall = nullptr;
        f.setHP(second, 0);
        f.director->update(kStep);
        CHECK(f.stage.takenOut == std::vector<EntityID>{f.wild, second});
        CHECK(f.registry.alive(second)); // not wild: the stage's to keep or destroy
        const auto defeated = TestEvents::drain<OpponentDefeated>(f.events);
        REQUIRE(defeated.size() == 2);
        CHECK(defeated[0].wild);
        CHECK_FALSE(defeated[1].wild);
        CHECK(defeated[0].team); // both are the setup's
        CHECK(defeated[1].team);
        CHECK_FALSE(defeated[0].leader);
        CHECK(defeated[1].leader);
        CHECK(defeated[0].position == std::optional<Vec2f>{Vec2f{stood.x, stood.y}}); // back from its dash
    }

    TEST_CASE("the end of a battle with a venue: leave, then BattleEnded, then onDone")
    {
        VenueFixture f;
        std::vector<std::string> order;
        // Whether BattleEnded is queued by then: pass delivered everything before it.
        const auto queued = [&] { return f.events.pendingCount() > 0 ? ", ended" : ", not ended"; };
        f.stage.onCall = [&] { order.push_back(f.stage.calls.back() + queued()); };
        const auto onDone = [&](BattleOutcome) { order.push_back(std::string("done") + queued()); };
        REQUIRE(f.director->start(f.venueSetup({f.wild}), onDone).ok());
        f.pass(4);
        f.setHP(f.player, 0);
        f.pass(5);
        CHECK(order == Calls{"enter, not ended", "leave, not ended", "done, ended"});
        CHECK(f.facts.ended == std::vector<BattleOutcome>{BattleOutcome::Lost});
    }

    TEST_CASE("lost with a venue: the player's HP is back at once, and the Outro still runs")
    {
        VenueFixture f;
        const EntityID second = f.creature(3 * kTile, 0.f, 19);
        REQUIRE(f.director->start(f.venueSetup({f.wild, second}), f.record()).ok());
        f.pass(4);
        f.setHP(f.wild, 7);
        f.setHP(f.player, 0);
        f.pass(1);
        CHECK(f.director->phase() == BattlePhase::Outro);
        CHECK(f.hp(f.player) == 24);
        CHECK(f.outcomes.empty());
        f.pass(4);
        CHECK_FALSE(f.director->isRunning());
        CHECK(f.outcomes == std::vector<BattleOutcome>{BattleOutcome::Lost});
        CHECK(f.stage.calls == Calls{"enter", "leave"});
        CHECK(f.hp(f.wild) == 7);
        for (EntityID id : {f.player, f.wild, second})
            CHECK_FALSE(f.involved(id));
    }

    TEST_CASE("a map change in any phase with a venue: forget and not leave, Aborted, no onDone")
    {
        struct Case
        {
            std::string name;
            int steps;         // passed before the change
            bool faint;        // the first opponent faints after the Intro
            bool lose;         // the player does
            Calls calls;       // all of them, after the change
            BattlePhase phase; // at the change
        };
        const std::vector<Case> cases{
            {"Intro, before enter", 1, false, false, Calls{"forget"}, BattlePhase::Intro},
            {"Intro, after enter", 2, false, false, Calls{"enter", "forget"}, BattlePhase::Intro},
            {"Fighting", 5, false, false, Calls{"enter", "forget"}, BattlePhase::Fighting},
            {"SendOut", 5, true, false, Calls{"enter", "takeOut", "forget"}, BattlePhase::SendOut},
            {"Ending", 5, false, true, Calls{"enter", "forget"}, BattlePhase::Ending},
            {"Outro, before leave", 5, false, true, Calls{"enter", "forget"}, BattlePhase::Outro},
            {"Outro, after leave: nothing to forget", 7, false, true, Calls{"enter", "leave"}, BattlePhase::Outro},
        };
        for (const Case &c : cases)
        {
            CAPTURE(c.name);
            VenueFixture f;
            if (c.phase == BattlePhase::Ending)
                f.cfg.battle.ending = 0.5f;
            const EntityID second = f.creature(3 * kTile, 0.f, 19);
            REQUIRE(f.director->start(f.venueSetup({f.wild, second}), f.record()).ok());
            for (int i = 0; i < c.steps; ++i)
            {
                if (i == 4 && c.faint)
                    f.setHP(f.wild, 0);
                if (i == 4 && c.lose)
                    f.setHP(f.player, 0);
                f.pass(1);
            }
            REQUIRE(f.director->phase() == c.phase);

            f.registry.clear(); // what the map load did before publishing MapLoaded
            f.events.publish(MapLoaded{"second", EntityID{}, EntityID{}});
            f.events.dispatch();
            CHECK(f.director->phase() == BattlePhase::None);
            CHECK_FALSE(f.director->area().has_value());
            CHECK(f.facts.ended == std::vector<BattleOutcome>{BattleOutcome::Aborted});
            f.pass(8);
            CHECK(f.stage.calls == c.calls);
            CHECK(f.outcomes.empty());
        }
    }

    TEST_CASE("a battle with a venue that ends another way leaves through the Outro too")
    {
        VenueFixture f;
        REQUIRE(f.director->start(f.venueSetup({f.wild}), f.record()).ok());
        f.pass(4);
        BattleOutcome expected = BattleOutcome::Aborted;
        SUBCASE("the player fled, which canFlee allows")
        {
            f.registry.get<PositionComponent>(f.player)->x = -20 * kTile;
            expected = BattleOutcome::Fled;
        }
        SUBCASE("the last opponent was destroyed by other code") { f.registry.destroy(f.wild); }
        SUBCASE("the player was destroyed by other code") { f.registry.destroy(f.player); }
        f.pass(1);
        CHECK(f.director->phase() == BattlePhase::Outro);
        f.pass(4);
        CHECK_FALSE(f.director->isRunning());
        CHECK(f.outcomes == std::vector<BattleOutcome>{expected});
        CHECK(f.stage.calls == Calls{"enter", "leave"});
    }

    TEST_CASE("with canFlee false no distance ends the battle, with or without a venue (D143)")
    {
        for (const bool withVenue : {true, false})
        {
            CAPTURE(withVenue);
            VenueFixture f;
            BattleSetup setup = f.venueSetup({f.wild});
            if (!withVenue)
                setup.venue.reset();
            setup.canFlee = false;
            REQUIRE(f.director->start(setup, f.record()).ok());
            f.pass(4);
            f.registry.get<PositionComponent>(f.player)->x = -100 * kTile;
            f.pass(8);
            CHECK(f.director->phase() == BattlePhase::Fighting);
            CHECK(f.outcomes.empty());
        }
    }

    TEST_CASE("a refused start has the stage take its party back")
    {
        VenueFixture f;
        const EntityID fainted = f.creature(3 * kTile, 0.f, 19);
        f.setHP(fainted, 0);
        f.stage.party = {f.wild, fainted};
        const BattleSetup setup = f.venueSetup(f.stage.makeParty(EntityID{}));
        const Result<void, BattleError> refused = f.director->start(setup, f.record());
        REQUIRE_FALSE(refused.ok());
        CHECK(refused.error() == BattleError::Dead);
        CHECK(f.stage.calls == Calls{"makeParty", "leave"});
        CHECK_FALSE(f.director->isRunning());
        CHECK_FALSE(f.involved(f.wild));
        f.pass(4);
        CHECK(f.stage.calls.size() == 2);
        CHECK(f.outcomes.empty());
    }

    TEST_CASE("a start refused because a battle runs doesn't take that battle's field away")
    {
        VenueFixture f;
        const EntityID other = f.creature(3 * kTile, 0.f, 19);
        SUBCASE("the running one has a venue: its own leave comes")
        {
            REQUIRE(f.director->start(f.venueSetup({f.wild}), f.record()).ok());
            f.pass(5);
            CHECK_FALSE(f.director->start(f.venueSetup({other}), f.record()).ok());
            CHECK(f.stage.calls == Calls{"enter"});
            CHECK(f.director->area().has_value());

            f.setHP(f.wild, 0);
            f.pass(3); // into the Outro, up to its leave
            REQUIRE(f.director->phase() == BattlePhase::Outro);
            REQUIRE(f.stage.calls == Calls{"enter", "takeOut", "leave"});
            CHECK_FALSE(f.director->start(f.venueSetup({other}), f.record()).ok()); // no other leave would come for it
            CHECK(f.stage.calls == Calls{"enter", "takeOut", "leave", "leave"});
        }
        SUBCASE("the running one has none: the refused one's party goes")
        {
            f.startWild();
            CHECK_FALSE(f.director->start(f.venueSetup({other}), f.record()).ok());
            CHECK(f.stage.calls == Calls{"leave"});
        }
        CHECK(f.director->isRunning());
        CHECK(f.outcomes.empty());
    }

    TEST_CASE("a battle without a venue and an Ending is Fighting from start to end and never calls the stage, however it ends")
    {
        VenueFixture f;
        const EntityID second = f.creature(2 * kTile, kTile, 19);
        const EntityID gone = f.creature(0.f, 0.f, 1);
        f.registry.destroy(gone);
        CHECK(f.director->phase() == BattlePhase::None);
        CHECK(f.director->phaseProgress() == 0.f);
        CHECK_FALSE(f.startGroup({f.wild, gone}, 1).ok());

        REQUIRE(f.startGroup({f.wild, second}, 1).ok());
        CHECK(f.director->phase() == BattlePhase::Fighting);
        SUBCASE("won, the second opponent joining in the step of the faint")
        {
            f.setHP(f.wild, 0);
            f.pass(1);
            CHECK(f.director->phase() == BattlePhase::Fighting);
            CHECK(f.fights(second));
            f.setHP(second, 0);
            f.pass(1);
            CHECK(f.outcomes == std::vector<BattleOutcome>{BattleOutcome::Won});
        }
        SUBCASE("lost")
        {
            f.setHP(f.player, 0);
            f.pass(1);
            CHECK(f.outcomes == std::vector<BattleOutcome>{BattleOutcome::Lost});
        }
        SUBCASE("fled")
        {
            f.registry.get<PositionComponent>(f.player)->x = -20 * kTile;
            f.pass(1);
            CHECK(f.outcomes == std::vector<BattleOutcome>{BattleOutcome::Fled});
        }
        SUBCASE("the map changed")
        {
            f.registry.clear();
            f.events.publish(MapLoaded{"second", EntityID{}, EntityID{}});
            f.pass(1);
            CHECK(f.outcomes.empty());
        }
        CHECK(f.director->phase() == BattlePhase::None);
        CHECK(f.stage.calls.empty());
    }

    TEST_CASE("outside Fighting no move starts, no hit counts and no press is kept")
    {
        VenueFixture f;
        const std::vector<EntityID> birds = f.flock(3);
        for (EntityID id : {f.player, birds[0], birds[1]})
            f.registry.get<ActorIntentComponent>(id)->move = {1.f, 0.f};
        MovesetComponent &moves = f.registry.add<MovesetComponent>(f.player);
        moves.slots[0] = f.assets->handle<MoveMetadata>("tackle");
        moves.count = 1;
        BattleSetup setup = f.venueSetup(birds);
        setup.atOnce = 2;
        REQUIRE(f.director->start(setup, f.record()).ok());

        const auto nothingHappens = [&](BattlePhase phase)
        {
            CAPTURE(static_cast<int>(phase));
            REQUIRE(f.director->phase() == phase);
            const int before = f.hp(f.player);
            const Result<void, BattleError> used = f.director->useMove(f.player, 0, {kTile, 0.f});
            REQUIRE_FALSE(used.ok());
            CHECK(used.error() == BattleError::NotInBattle);
            f.attackOf(f.player) = AttackRequest{0, {kTile, 0.f}};
            f.director->update(0.f);
            CHECK_FALSE(dashing(f.registry, f.player));
            CHECK_FALSE(f.keptOf(f.player).has_value());
            f.attackOf(f.player).reset(); // ConsumeInputPresses does it
            std::vector<MoveHit> hits{f.hit(birds[1], f.player)};
            f.director->resolveHits(hits);
            CHECK(hits.empty());
            CHECK(f.hp(f.player) == before);
        };

        nothingHappens(BattlePhase::Intro);
        CHECK(f.registry.get<ActorIntentComponent>(birds[0])->move == Vec2f{0.f, 0.f}); // no brain writes it now
        CHECK(f.registry.get<ActorIntentComponent>(f.player)->move == Vec2f{1.f, 0.f}); // PlayerIntent's to hold
        f.pass(4);
        REQUIRE(f.director->phase() == BattlePhase::Fighting);

        // The hits of one step count together (D106), though the first one begins the SendOut.
        f.registry.get<ActorIntentComponent>(birds[1])->move = {1.f, 0.f};
        f.setCooldown(f.player, 10.f);
        f.attackOf(f.player) = AttackRequest{0, {kTile, 0.f}};
        f.director->update(0.f);
        REQUIRE(f.keptOf(f.player).has_value()); // refused for its cooldown
        f.setHP(birds[0], 1);
        std::vector<MoveHit> hits{f.hit(f.player, birds[0]), f.hit(birds[1], f.player)};
        f.director->resolveHits(hits);
        CHECK(f.hp(f.player) < 24);
        CHECK_FALSE(f.keptOf(f.player).has_value());
        CHECK(f.fights(birds[1]));
        CHECK(f.registry.get<ActorIntentComponent>(birds[1])->move == Vec2f{0.f, 0.f});
        nothingHappens(BattlePhase::SendOut);

        f.pass(4);
        REQUIRE(f.director->phase() == BattlePhase::Fighting);
        CHECK(f.fights(birds[2]));
        f.cfg.battle.ending = 0.5f;
        f.setHP(f.player, 0);
        f.pass(1);
        nothingHappens(BattlePhase::Ending);
        f.pass(4);
        nothingHappens(BattlePhase::Outro);
    }

    TEST_CASE("a battle won or lost goes on for battle.ending s: everyone is in it still, and nobody is told before (D186)")
    {
        VenueFixture f; // its steps of 1/8 s; no venue
        f.cfg.battle.ending = 0.5f;
        const EntityID second = f.creature(3 * kTile, 0.f, 19);
        f.registry.add<WildComponent>(second);
        REQUIRE(f.director->start({f.player, {f.wild, second}, 2}, f.record()).ok());
        f.pass(1);
        BattleOutcome expected = BattleOutcome::Won;
        SUBCASE("won")
        {
            f.setHP(f.wild, 0);
            f.setHP(second, 0);
        }
        SUBCASE("lost")
        {
            f.setHP(f.player, 0);
            expected = BattleOutcome::Lost;
        }
        f.pass(1);
        CHECK(f.director->phase() == BattlePhase::Ending);
        CHECK(f.director->isRunning());
        CHECK(f.director->isDecided());
        CHECK(f.director->phaseProgress() == 0.f);
        CHECK(f.director->area().has_value());
        CHECK(f.isCombatant(f.player));
        CHECK(f.facts.defeated.size() == (expected == BattleOutcome::Won ? 2u : 0u)); // at once, and so the exp
        CHECK(f.hp(f.player) == 24);
        f.pass(3);
        CHECK(f.director->phase() == BattlePhase::Ending);
        CHECK(f.director->phaseProgress() == 0.75f);
        CHECK(f.facts.ended.empty());
        CHECK(f.outcomes.empty());
        f.pass(1);
        CHECK_FALSE(f.director->isRunning());
        CHECK_FALSE(f.director->isDecided());
        CHECK(f.facts.ended == std::vector<BattleOutcome>{expected});
        CHECK(f.outcomes == std::vector<BattleOutcome>{expected});
        CHECK_FALSE(f.isCombatant(f.player));
        CHECK(f.stage.calls.empty());
    }

    TEST_CASE("the Ending lasts until what is in the air and its art are over (D186)")
    {
        for (int kind = 0; kind < 8; ++kind)
        {
            CAPTURE(kind);
            VenueFixture f;
            f.cfg.battle.ending = 0.25f;
            REQUIRE(f.director->start({f.player, {f.wild}}, f.record()).ok());
            const EntityID effect = f.registry.create();
            switch (kind)
            {
            case 0: f.registry.add<WaveComponent>(effect); break;
            case 1: f.registry.add<ProjectileComponent>(effect); break;
            case 2: f.registry.add<BurstComponent>(effect); break;
            case 3: f.registry.add<ConeComponent>(effect); break;
            case 4: f.registry.add<WaveEndComponent>(effect); break;
            case 5: f.registry.add<ProjectileEndComponent>(effect); break;
            case 6: f.registry.add<ConeEndComponent>(effect); break;
            default: f.registry.add<OneShotComponent>(effect); break;
            }
            f.setHP(f.wild, 0);
            f.pass(9);
            CHECK(f.director->phase() == BattlePhase::Ending);
            CHECK(f.director->phaseProgress() == 1.f);
            f.registry.destroy(effect);
            f.pass(1);
            CHECK(f.outcomes == std::vector<BattleOutcome>{BattleOutcome::Won});
        }
    }

    TEST_CASE("the last one is withdrawn: Caught with the next update, and nobody was defeated (D229)")
    {
        Fixture f;
        GroupFacts facts(f.events);
        const std::vector<EntityID> birds = f.flock(1);
        REQUIRE(f.startGroup(birds, 1).ok());
        CHECK(f.director->caughtName().empty());
        REQUIRE(f.director->canWithdraw(f.wild));
        f.director->withdraw(f.wild);
        CHECK(f.registry.alive(f.wild)); // the caller's to destroy
        CHECK_FALSE(f.involved(f.wild));
        CHECK_FALSE(f.director->canWithdraw(f.wild));
        CHECK(f.director->isRunning());
        CHECK(f.outcomes.empty());

        f.director->update(kStep);
        f.events.dispatch();
        CHECK_FALSE(f.director->isRunning());
        CHECK(f.outcomes == std::vector<BattleOutcome>{BattleOutcome::Caught});
        CHECK(facts.ended == std::vector<BattleOutcome>{BattleOutcome::Caught});
        CHECK(facts.defeated.empty());
        CHECK(facts.fainted.empty());
        CHECK_FALSE(f.isCombatant(f.player));
        CHECK(f.director->caughtName() == f.assets->find<Species>("charmander")->name);
    }

    TEST_CASE("the next reserve joins for one that is withdrawn, a reserve just leaves, and the last faint still wins")
    {
        Fixture f;
        const std::vector<EntityID> birds = f.flock(3);
        REQUIRE(f.startGroup(birds, 1).ok());
        REQUIRE(f.waits(birds[1]));
        REQUIRE(f.director->canWithdraw(birds[1]));
        f.director->withdraw(birds[1]);
        CHECK_FALSE(f.involved(birds[1]));
        f.director->update(kStep);
        CHECK(f.rosterIds() == std::vector<EntityID>{birds[0], birds[2]});
        CHECK(f.fights(birds[0]));
        CHECK(f.waits(birds[2]));

        f.director->withdraw(birds[0]);
        f.director->update(kStep);
        CHECK(f.rosterIds() == std::vector<EntityID>{birds[2]});
        CHECK(f.fights(birds[2]));

        f.setHP(birds[2], 0);
        f.director->update(kStep);
        CHECK(f.outcomes == std::vector<BattleOutcome>{BattleOutcome::Won});
    }

    TEST_CASE("one that dashes is put back at its origin when it is withdrawn (D104)")
    {
        Fixture f;
        f.readyToFight();
        f.registry.add<MovesetComponent>(f.wild) = MovesetComponent{*f.registry.get<MovesetComponent>(f.player)};
        f.startWild();
        REQUIRE(f.director->useMove(f.wild, 0, {0.f, 0.f}).ok());
        const float x = f.registry.get<PositionComponent>(f.wild)->x;
        for (int i = 0; i < 120 && f.registry.get<PositionComponent>(f.wild)->x == x; ++i)
            f.step();
        REQUIRE(f.registry.get<PositionComponent>(f.wild)->x < x);
        f.director->withdraw(f.wild);
        CHECK(f.registry.get<PositionComponent>(f.wild)->x == x);
        CHECK_FALSE(dashing(f.registry, f.wild));
    }

    TEST_CASE("who can't be withdrawn: a stranger, the player, one without HP, and anybody of a team or a decided battle")
    {
        Fixture f;
        CHECK_FALSE(f.director->canWithdraw(f.wild)); // no battle
        const EntityID stranger = f.creature(kTile, 0.f, 10);
        BattleSetup setup{f.player, {f.wild}};
        SUBCASE("a stranger, the player")
        {
            REQUIRE(f.director->start(setup, f.record()).ok());
            CHECK(f.director->canWithdraw(f.wild));
            CHECK_FALSE(f.director->canWithdraw(stranger));
            CHECK_FALSE(f.director->canWithdraw(f.player));
        }
        SUBCASE("no HP left")
        {
            REQUIRE(f.director->start(setup, f.record()).ok());
            f.setHP(f.wild, 0);
            CHECK_FALSE(f.director->canWithdraw(f.wild));
        }
        SUBCASE("a team")
        {
            setup.team = true;
            REQUIRE(f.director->start(setup, f.record()).ok());
            CHECK_FALSE(f.director->canWithdraw(f.wild));
        }
        SUBCASE("lost already")
        {
            f.cfg.battle.ending = 0.5f;
            REQUIRE(f.director->start(setup, f.record()).ok());
            f.setHP(f.player, 0);
            f.director->update(kStep);
            REQUIRE(f.director->isDecided());
            CHECK_FALSE(f.director->canWithdraw(f.wild));
        }
    }

    TEST_CASE("the Ending of a catch lasts until its ball lies still, and one that missed holds nothing up (D229)")
    {
        VenueFixture f; // its steps of 1/8 s; no venue
        f.cfg.battle.ending = 0.25f;
        REQUIRE(f.director->start({f.player, {f.wild}}, f.record()).ok());
        const EntityID ball = f.registry.create();
        f.registry.add<ThrownBallComponent>(ball).caught = true;
        f.registry.add<ThrownBallComponent>(f.registry.create());
        f.director->withdraw(f.wild);
        f.registry.destroy(f.wild);
        f.pass(9);
        CHECK(f.director->phase() == BattlePhase::Ending);
        f.registry.remove<ThrownBallComponent>(ball);
        f.pass(1);
        CHECK(f.outcomes == std::vector<BattleOutcome>{BattleOutcome::Caught});
    }

    TEST_CASE("a battle fled from, or whose side is gone, has no Ending (D186)")
    {
        VenueFixture f;
        f.cfg.battle.ending = 0.5f;
        REQUIRE(f.director->start({f.player, {f.wild}}, f.record()).ok());
        f.registry.add<WaveComponent>(f.registry.create()); // still in the air
        BattleOutcome expected = BattleOutcome::Aborted;
        SUBCASE("fled")
        {
            f.registry.get<PositionComponent>(f.player)->x = -20 * kTile;
            expected = BattleOutcome::Fled;
        }
        SUBCASE("the opponent is gone") { f.registry.destroy(f.wild); }
        f.pass(1);
        CHECK_FALSE(f.director->isRunning());
        CHECK(f.outcomes == std::vector<BattleOutcome>{expected});
    }

    TEST_CASE("the player's dash goes on in SendOut, and the Outro puts it back at its origin (D104)")
    {
        VenueFixture f;
        f.readyToFight();
        f.registry.remove<WildComponent>(f.wild);
        const EntityID second = f.creature(0.f, 3 * kTile, 19);
        REQUIRE(f.director->start(f.venueSetup({f.wild, second}), f.record()).ok());
        f.pass(4);
        const auto dashAway = [&]
        {
            REQUIRE(f.director->useMove(f.player, 0, {0.f, -100.f}).ok());
            for (int i = 0; i < 120 && f.registry.get<PositionComponent>(f.player)->y == 0.f; ++i)
                f.step();
            REQUIRE(f.registry.get<PositionComponent>(f.player)->y < 0.f);
        };

        dashAway();
        f.setHP(f.wild, 0);
        f.director->update(kStep);
        REQUIRE(f.director->phase() == BattlePhase::SendOut);
        CHECK(dashing(f.registry, f.player));
        for (int i = 0; i < 120 && f.director->phase() == BattlePhase::SendOut; ++i)
            f.step();
        for (int i = 0; i < 120 && dashing(f.registry, f.player); ++i)
            f.step();
        REQUIRE(f.director->phase() == BattlePhase::Fighting);
        CHECK(f.registry.get<PositionComponent>(f.player)->y == 0.f);

        f.setCooldown(f.player, 0.f);
        dashAway();
        f.setHP(second, 0);
        f.director->update(kStep);
        REQUIRE(f.director->phase() == BattlePhase::Outro);
        CHECK_FALSE(dashing(f.registry, f.player));
        CHECK(f.registry.get<PositionComponent>(f.player)->y == 0.f);
    }

    TEST_CASE("defeats and the end checks go on in SendOut")
    {
        VenueFixture f;
        const EntityID second = f.creature(3 * kTile, 0.f, 19);
        REQUIRE(f.director->start(f.venueSetup({f.wild, second}), f.record()).ok());
        f.pass(4);
        f.setHP(f.wild, 0);
        f.pass(2);
        REQUIRE(f.director->phase() == BattlePhase::SendOut);
        BattleOutcome expected = BattleOutcome::Aborted;
        Calls calls{"enter", "takeOut", "leave"}; // nobody is brought in
        SUBCASE("the one to come loses its HP: Won")
        {
            f.setHP(second, 0);
            expected = BattleOutcome::Won;
            calls = {"enter", "takeOut", "takeOut", "leave"};
        }
        SUBCASE("the player does: Lost")
        {
            f.setHP(f.player, 0);
            expected = BattleOutcome::Lost;
        }
        SUBCASE("the one to come is gone: Aborted") { f.registry.destroy(second); }
        f.pass(1);
        CHECK(f.director->phase() == BattlePhase::Outro);
        f.pass(4);
        CHECK(f.outcomes == std::vector<BattleOutcome>{expected});
        CHECK(f.stage.calls == calls);
    }

    TEST_CASE("a fade of 0 s still enters and leaves, and onDone may start the next battle with a venue")
    {
        VenueFixture f;
        f.cfg.battle.fade = 0.f;
        const EntityID next = f.creature(3 * kTile, 0.f, 19);
        bool restarted = false;
        const auto onDone = [&](BattleOutcome)
        { restarted = f.director->start(f.venueSetup({next}), f.record()).ok(); };
        REQUIRE(f.director->start(f.venueSetup({f.wild}), onDone).ok());
        f.pass(1);
        CHECK(f.director->phase() == BattlePhase::Fighting);
        CHECK(f.stage.calls == Calls{"enter"});
        f.setHP(f.wild, 0);
        f.pass(2); // decided, then the Outro
        CHECK(restarted);
        CHECK(f.stage.calls == Calls{"enter", "takeOut", "leave"});
        CHECK(f.director->phase() == BattlePhase::Intro); // the next one's
        CHECK(f.rosterIds() == std::vector<EntityID>{next});
        f.pass(1);
        CHECK(f.director->phase() == BattlePhase::Fighting);
        CHECK(f.stage.calls == Calls{"enter", "takeOut", "leave", "enter"});
        CHECK(f.fights(next));
        CHECK(f.outcomes.empty());
    }

    // --- the player's team (wild_pokemon WP12, D231) ---

    TEST_CASE("without HP but with a team: SendOut without the stage, then the next one - Lost when nobody is left")
    {
        VenueFixture f; // its steps of 1/8 s, 1/2 s to send out; no venue
        TestPlayerTeam team{f.registry};
        f.director = std::make_unique<BattleDirector>(f.registry, f.health, *f.assets, f.events, f.random, f.cfg, f.stage, &team);
        f.startWild();
        f.setHP(f.player, 0);
        f.pass(1);
        CHECK(f.director->phase() == BattlePhase::SendOut);
        CHECK(f.director->phaseProgress() == 0.f);
        CHECK(f.registry.has<DownComponent>(f.player));
        CHECK(f.director->useMove(f.player, 0, {}).error() == BattleError::NotInBattle);
        f.pass(3);
        CHECK(f.director->isPlayerDown());
        CHECK(team.calls.empty());
        f.pass(1);
        CHECK(f.director->phase() == BattlePhase::Fighting);
        CHECK_FALSE(f.registry.has<DownComponent>(f.player));
        CHECK(team.calls == std::vector<std::string>{"sendOut"});
        CHECK(f.outcomes.empty());

        f.setHP(f.player, 0);
        f.pass(1);
        CHECK(f.outcomes == std::vector<BattleOutcome>{BattleOutcome::Lost});
        CHECK(team.calls == std::vector<std::string>{"sendOut", "heal", "back"});
        CHECK(f.stage.calls.empty());
    }

    TEST_CASE("nobody changes places before the exp of the last defeat is given: a flight waits for it (D217)")
    {
        VenueFixture f;
        TestPlayerTeam team{f.registry};
        team.another = true; // one was sent out already
        f.director = std::make_unique<BattleDirector>(f.registry, f.health, *f.assets, f.events, f.random, f.cfg, f.stage, &team);
        const std::vector<EntityID> birds = f.flock(2);
        REQUIRE(f.startGroup(birds, 2).ok());
        f.registry.get<PositionComponent>(f.player)->x = -20 * kTile; // far from both
        f.setHP(birds[0], 0);
        f.director->update(kStep);
        f.director->update(kStep);
        CHECK(f.director->isRunning());
        CHECK(team.calls.empty());
        f.events.dispatch();
        f.director->update(kStep);
        CHECK(f.outcomes == std::vector<BattleOutcome>{BattleOutcome::Fled});
        CHECK(team.calls == std::vector<std::string>{"stand up", "back"});
    }

    TEST_CASE("no switch before the exp of a defeat is given, so it goes to who won it (D217, D233)")
    {
        VenueFixture f;
        TestPlayerTeam team{f.registry};
        f.director = std::make_unique<BattleDirector>(f.registry, f.health, *f.assets, f.events, f.random, f.cfg, f.stage, &team);
        const std::vector<EntityID> birds = f.flock(2);
        REQUIRE(f.startGroup(birds, 2).ok());
        const auto press = [&f] { f.registry.get<ActorIntentComponent>(f.player)->switchTo = 1; };
        f.setHP(birds[0], 0);
        press();
        f.director->update(kStep);
        CHECK(f.director->isRunning());
        CHECK(team.calls.empty());
        CHECK_FALSE(f.registry.get<ActorIntentComponent>(f.player)->switchTo.has_value()); // gone, not kept
        f.events.dispatch();
        f.director->update(kStep);
        CHECK(team.calls.empty());
        press();
        f.director->update(kStep);
        CHECK(team.calls == std::vector<std::string>{"sendOut"});
    }

    TEST_CASE("every built-in move motion type has a built-in handler")
    {
        const auto types = MotionRegistry::withBuiltinMotions().types();
        REQUIRE_FALSE(types.empty());
        CHECK(MoveRunner::withBuiltinMotions().missing(types) == std::vector<std::string>{});
    }
}

} // namespace pokemon_rpg
