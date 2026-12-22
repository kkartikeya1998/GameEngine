// Tests for BattleStage (pokemon_rpg/session/BattleStage.h, trainer_battle T06a,
// D147): what each call does to the world around a battle, and that leave undoes
// it. Driven directly, without a director, on an open map with the session's own
// navigation, edge and index; the team is TestTeam.h's. A whole battle in a
// session: TeamBattleTests. The order of the calls: BattleDirectorTests.
#include <doctest/doctest.h>

#include <cmath>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "TestTeam.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/DirectionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/math/AABB.h"
#include "engine/physics/SpatialIndex.h"
#include "pokemon_rpg/content/metadata/Species.h"
#include "pokemon_rpg/domain/battle/BattleDirector.h"
#include "pokemon_rpg/domain/health/HealthService.h"
#include "pokemon_rpg/ecs/battle/CreatureComponent.h"
#include "pokemon_rpg/ecs/battle/TeamComponent.h"
#include "pokemon_rpg/ecs/health/HealthComponent.h"
#include "pokemon_rpg/ecs/interaction/InteractableComponent.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"
#include "pokemon_rpg/ecs/npc/NpcComponent.h"
#include "pokemon_rpg/ecs/presence/AwayComponent.h"
#include "pokemon_rpg/session/BattleBounds.h"
#include "pokemon_rpg/session/BattleStage.h"
#include "pokemon_rpg/session/SessionNavigation.h"
#include "pokemon_rpg/session/SessionSpatial.h"
#include "pokemon_rpg/world/Map.h"

namespace pokemon_rpg
{
using engine::AABB;
using engine::CollisionComponent;
using engine::Direction;
using engine::DirectionComponent;
using engine::EntityID;
using engine::PositionComponent;
using engine::Registry;
using engine::SpatialIndex;
using engine::Vec2f;

namespace
{
    constexpr float T = 64.f;

    struct Fixture
    {
        explicit Fixture(const std::string &folder) : team(folder)
        {
            SessionSpatial::rebuild(spatial, registry, map); // sizes the grid
            player = creature(TestTeam::kPlayer, Direction::UP);
            leader = creature(TestTeam::kLeader, Direction::DOWN);
            registry.add<TeamComponent>(leader).field = TestTeam::kField;
            registry.add<InteractableComponent>(leader, "battleThenGift").targetKey = "start/leader";
        }

        TestTeam team;
        Map map{20, 12, T};
        Registry registry;
        SpatialIndex spatial;
        BattleBounds bounds;
        SessionNavigation navigation{map, registry, spatial, &bounds};
        HealthService health{registry};
        BattleStage stage{registry, spatial, navigation, bounds, health, team.content, T};
        EntityID player{};
        EntityID leader{};

        // A solid 16 x 16 box whose bottom centre is `at`, indexed there.
        EntityID solid(Vec2f at)
        {
            const EntityID id = registry.create();
            registry.add<PositionComponent>(id, at.x, at.y);
            registry.add<CollisionComponent>(id, 0.f, 0.f, 16.f, 16.f);
            SessionSpatial::reindex(spatial, registry, id, T);
            return id;
        }

        EntityID creature(Vec2f at, Direction facing = Direction::DOWN)
        {
            const EntityID id = solid(at);
            registry.add<CreatureComponent>(id);
            registry.add<DirectionComponent>(id, facing);
            registry.add<ElevationComponent>(id);
            registry.add<HealthComponent>(id, 19, 19);
            return id;
        }

        BattleSetup setup(std::vector<EntityID> opponents, std::size_t atOnce = 1) const
        {
            BattleSetup result{player, std::move(opponents), atOnce};
            result.venue = BattleVenue::inField(TestTeam::kField, TestTeam::kLeader);
            return result;
        }

        bool present(EntityID id) const { return registry.has<PositionComponent>(id); }
        // Alive, but not in the world: neither a position nor in the index.
        bool away(EntityID id) const
        {
            return registry.alive(id) && registry.has<AwayComponent>(id) && !present(id) && !spatial.contains(id);
        }

        Vec2f at(EntityID id) const
        {
            const auto *position = registry.get<PositionComponent>(id);
            REQUIRE(position != nullptr);
            return {position->x, position->y};
        }
        AABB boxOf(EntityID id) const
        {
            const Vec2f where = at(id);
            return registry.get<CollisionComponent>(id)->resolve(where.x, where.y);
        }
        Direction facing(EntityID id) const { return registry.get<DirectionComponent>(id)->facing; }
        int hp(EntityID id) const { return registry.get<HealthComponent>(id)->currentHP; }
        void setHP(EntityID id, int hp) { registry.get<HealthComponent>(id)->currentHP = hp; }

        void move(EntityID id, Vec2f to)
        {
            *registry.get<PositionComponent>(id) = PositionComponent{to.x, to.y};
            SessionSpatial::reindex(spatial, registry, id, T);
        }

        // Whether `id` stands beside `place`, clear of `other`, at most `distance` from it on each axis.
        bool beside(EntityID id, Vec2f place, EntityID other, float distance) const
        {
            const Vec2f where = at(id);
            return where != place && std::abs(where.x - place.x) <= distance &&
                   std::abs(where.y - place.y) <= distance && !boxOf(id).intersects(boxOf(other));
        }

        std::size_t awayCount() const { return registry.collect<AwayComponent>().size(); }
    };
}

TEST_SUITE("BattleStage")
{
    TEST_CASE("makeParty: the leader as it stands, then its members as Pokemon of their species, away")
    {
        Fixture f("battle_stage_party");
        const std::vector<EntityID> party = f.stage.makeParty(f.leader);
        REQUIRE(party.size() == 3);
        CHECK(party[0] == f.leader);
        CHECK(f.at(f.leader) == TestTeam::kLeader); // until enter: the screen is still fading
        struct Member
        {
            const char *species;
            int level;
            int hp; // 2 * base * level / 100 + level + 10, of a base of 39 and of 45
        };
        const std::vector<Member> members{{"charmander", 6, 20}, {"bulbasaur", 7, 23}};
        for (std::size_t i = 0; i < members.size(); ++i)
        {
            CAPTURE(i);
            const EntityID id = party[i + 1];
            CHECK(f.away(id));
            const auto *creature = f.registry.get<CreatureComponent>(id);
            REQUIRE(creature != nullptr);
            CHECK(creature->species == f.team.loaded.assets.handle<Species>(members[i].species));
            CHECK(creature->level == members[i].level);
            CHECK(f.hp(id) == members[i].hp);
            REQUIRE(f.registry.has<CollisionComponent>(id));
            CHECK(f.registry.get<CollisionComponent>(id)->width == 32.f); // its form's
        }
        CHECK_FALSE(f.bounds.area.has_value());
    }

    TEST_CASE("makeParty of one that leads no team of the content: itself alone")
    {
        Fixture f("battle_stage_no_team");
        const EntityID other = f.creature({100.f, 100.f});
        CHECK(f.stage.makeParty(other) == std::vector<EntityID>{other});
        f.registry.add<InteractableComponent>(other, "battleThenGift").targetKey = "start/other";
        CHECK(f.stage.makeParty(other) == std::vector<EntityID>{other});
        CHECK(f.awayCount() == 0);
    }

    TEST_CASE("enter: creatures and NPCs whose box reaches into the field go, all else stays")
    {
        Fixture f("battle_stage_bystanders");
        const EntityID inside = f.creature({700.f, 300.f});
        const EntityID across = f.creature({505.f, 300.f}); // its box reaches 1 px into it
        const EntityID touching = f.creature({504.f, 400.f});
        const EntityID npc = f.solid({700.f, 400.f});
        f.registry.add<NpcComponent>(npc);
        const EntityID noBox = f.registry.create();
        f.registry.add<PositionComponent>(noBox, 650.f, 300.f);
        f.registry.add<CreatureComponent>(noBox);
        const EntityID prop = f.solid({850.f, 300.f});
        const EntityID outside = f.creature({1000.f, 300.f});

        f.stage.enter(f.setup({f.leader}));
        for (EntityID id : {inside, across, npc, noBox})
            CHECK(f.away(id));
        CHECK(f.at(touching) == Vec2f{504.f, 400.f});
        CHECK(f.at(prop) == Vec2f{850.f, 300.f});
        CHECK(f.at(outside) == Vec2f{1000.f, 300.f});

        f.stage.leave();
        CHECK(f.at(inside) == Vec2f{700.f, 300.f});
        CHECK(f.at(across) == Vec2f{505.f, 300.f});
        CHECK(f.at(npc) == Vec2f{700.f, 400.f});
        CHECK(f.at(noBox) == Vec2f{650.f, 300.f});
        for (EntityID id : {inside, across, npc})
            CHECK(f.spatial.contains(id));
        CHECK(f.awayCount() == 0);
    }

    TEST_CASE("enter: both sides at their places, facing each other, inside the edge - who waits is away")
    {
        Fixture f("battle_stage_enter");
        const std::vector<EntityID> party = f.stage.makeParty(f.leader);
        f.stage.enter(f.setup(party));
        CHECK(f.at(f.player) == TestTeam::kPlayerPlace);
        CHECK(f.at(f.leader) == TestTeam::kOpponentPlace);
        CHECK(f.facing(f.player) == Direction::LEFT);
        CHECK(f.facing(f.leader) == Direction::RIGHT);
        CHECK(f.spatial.contains(f.player));
        CHECK(f.spatial.contains(f.leader));
        CHECK(f.away(party[1]));
        CHECK(f.away(party[2]));

        REQUIRE(f.bounds.area.has_value());
        CHECK(f.bounds.area->bounds() == TestTeam::kField);
        CHECK(f.bounds.fighters == std::vector<EntityID>{f.player, party[0], party[1], party[2]});
    }

    TEST_CASE("enter with two at a time: the second one beside the first, inside the field, both facing the player (D158)")
    {
        Fixture f("battle_stage_two");
        const std::vector<EntityID> party = f.stage.makeParty(f.leader);
        f.stage.enter(f.setup(party, 2));
        CHECK(f.at(party[0]) == TestTeam::kOpponentPlace);
        REQUIRE(f.present(party[1]));
        CHECK(f.beside(party[1], TestTeam::kOpponentPlace, party[0], 32.f));
        CHECK(f.bounds.area->containsBox(f.boxOf(party[1])));
        CHECK(f.facing(party[1]) == Direction::RIGHT);
        CHECK(f.away(party[2]));
    }

    TEST_CASE("bringIn: at the place, or beside whoever stands there, facing the player where it is now")
    {
        Fixture f("battle_stage_bring_in");
        const std::vector<EntityID> party = f.stage.makeParty(f.leader);
        f.stage.enter(f.setup(party));
        f.stage.takeOut(f.leader);
        SUBCASE("the place is free")
        {
            f.move(f.player, {608.f, 440.f}); // below it
            f.stage.bringIn(party[1], TestTeam::kOpponentPlace);
            CHECK(f.at(party[1]) == TestTeam::kOpponentPlace);
            CHECK(f.facing(party[1]) == Direction::DOWN);
        }
        SUBCASE("the player stands there")
        {
            f.move(f.player, TestTeam::kOpponentPlace);
            f.stage.bringIn(party[1], TestTeam::kOpponentPlace);
            CHECK(f.beside(party[1], TestTeam::kOpponentPlace, f.player, 32.f));
            CHECK(f.bounds.area->containsBox(f.boxOf(party[1])));
        }
        CHECK(f.spatial.contains(party[1]));
        CHECK(f.away(party[2]));
    }

    TEST_CASE("takeOut: gone at once and nobody's obstacle, but not destroyed - twice is once")
    {
        Fixture f("battle_stage_take_out");
        f.stage.enter(f.setup({f.leader}));
        f.setHP(f.leader, 0);
        f.stage.takeOut(f.leader);
        CHECK(f.away(f.leader));
        f.stage.takeOut(f.leader);
        CHECK(f.away(f.leader));
        CHECK(f.hp(f.leader) == 0); // leave's, not this call's
    }

    TEST_CASE("leave: both sides back where and as they stood, the leader with full HP, its members gone, no edge")
    {
        Fixture f("battle_stage_leave");
        const std::vector<EntityID> party = f.stage.makeParty(f.leader);
        f.setHP(f.player, 12);
        f.stage.enter(f.setup(party));
        f.move(f.player, TestTeam::kLeader); // even there: it makes room before the leader is back
        SUBCASE("won: the leader is away where it fainted")
        {
            f.setHP(f.leader, 0);
            f.stage.takeOut(f.leader);
            f.stage.bringIn(party[1], TestTeam::kOpponentPlace);
            f.stage.takeOut(party[1]);
            f.stage.bringIn(party[2], TestTeam::kOpponentPlace);
            f.stage.takeOut(party[2]);
        }
        SUBCASE("lost against the leader, which stands in the field, at the player's old place")
        {
            f.setHP(f.leader, 3);
            f.move(f.leader, TestTeam::kPlayer);
        }
        SUBCASE("lost against a member")
        {
            f.setHP(f.leader, 0);
            f.stage.takeOut(f.leader);
            f.stage.bringIn(party[1], TestTeam::kOpponentPlace);
        }

        f.stage.leave();
        for (int again = 0; again < 2; ++again)
        {
            CAPTURE(again);
            CHECK(f.at(f.player) == TestTeam::kPlayer);
            CHECK(f.facing(f.player) == Direction::UP);
            CHECK(f.hp(f.player) == 12); // the director's, not the stage's
            CHECK(f.at(f.leader) == TestTeam::kLeader);
            CHECK(f.facing(f.leader) == Direction::DOWN);
            CHECK(f.hp(f.leader) == 19);
            CHECK(f.spatial.contains(f.player));
            CHECK(f.spatial.contains(f.leader));
            for (std::size_t i = 1; i < party.size(); ++i)
            {
                CHECK_FALSE(f.registry.alive(party[i]));
                CHECK_FALSE(f.spatial.contains(party[i]));
            }
            CHECK_FALSE(f.bounds.area.has_value());
            CHECK(f.bounds.fighters.empty());
            CHECK(f.awayCount() == 0);

            // A second one finds nothing left to do, not even to move them back.
            f.move(f.player, {100.f, 100.f});
            f.stage.leave();
            CHECK(f.at(f.player) == Vec2f{100.f, 100.f});
            f.move(f.player, TestTeam::kPlayer);
        }
    }

    TEST_CASE("leave without an enter (a refused start): only who was made goes, nobody is moved or healed")
    {
        Fixture f("battle_stage_refused");
        const EntityID bystander = f.creature({700.f, 300.f});
        f.setHP(f.leader, 0);
        const std::vector<EntityID> party = f.stage.makeParty(f.leader);
        f.move(f.player, {100.f, 100.f});
        f.stage.leave();
        CHECK_FALSE(f.registry.alive(party[1]));
        CHECK_FALSE(f.registry.alive(party[2]));
        CHECK(f.at(f.player) == Vec2f{100.f, 100.f});
        CHECK(f.at(f.leader) == TestTeam::kLeader);
        CHECK(f.hp(f.leader) == 0);
        CHECK(f.at(bystander) == Vec2f{700.f, 300.f});
        CHECK(f.awayCount() == 0);
    }

    TEST_CASE("makeParty while a battle runs keeps what must come back - that battle's leave takes both teams")
    {
        Fixture f("battle_stage_party_twice");
        const EntityID bystander = f.creature({700.f, 300.f});
        const std::vector<EntityID> party = f.stage.makeParty(f.leader);
        f.stage.enter(f.setup(party));
        const std::vector<EntityID> refused = f.stage.makeParty(f.leader);
        REQUIRE(refused.size() == 3);
        CHECK(f.at(f.leader) == TestTeam::kOpponentPlace);
        CHECK(f.bounds.area.has_value());

        f.stage.leave();
        for (EntityID id : {party[1], party[2], refused[1], refused[2]})
            CHECK_FALSE(f.registry.alive(id));
        CHECK(f.at(f.player) == TestTeam::kPlayer);
        CHECK(f.at(f.leader) == TestTeam::kLeader);
        CHECK(f.at(bystander) == Vec2f{700.f, 300.f});
    }

    TEST_CASE("who finds their place taken comes back beside it: the player, the leader, a bystander")
    {
        Fixture f("battle_stage_taken");
        const Vec2f place{700.f, 300.f};
        const EntityID bystander = f.creature(place);
        f.stage.enter(f.setup({f.leader}));
        const EntityID onPlayer = f.creature(TestTeam::kPlayer); // they wandered there meanwhile
        const EntityID onLeader = f.creature(TestTeam::kLeader);
        const EntityID onBystander = f.creature(place);
        f.stage.leave();
        CHECK(f.beside(f.player, TestTeam::kPlayer, onPlayer, 2 * T));
        CHECK(f.beside(f.leader, TestTeam::kLeader, onLeader, 2 * T));
        CHECK(f.beside(bystander, place, onBystander, 2 * T));
    }

    TEST_CASE("everyone fights on the ground, and is back at the height they had: on a low rock, in a jump")
    {
        Fixture f("battle_stage_height");
        const EntityID rock = f.solid(TestTeam::kPlayer);
        f.registry.get<CollisionComponent>(rock)->sizeZ = 16.f;
        auto &onRock = *f.registry.get<ElevationComponent>(f.player);
        onRock.z = 16.f;
        onRock.floor.z = 16.f;
        auto &jumping = *f.registry.get<ElevationComponent>(f.leader);
        jumping.z = 30.f;
        jumping.mode = Airborne{0.f, 200.f, 0.2f};

        f.stage.enter(f.setup({f.leader}));
        for (EntityID id : {f.player, f.leader})
        {
            CHECK(f.registry.get<ElevationComponent>(id)->z == 0.f);
            CHECK(f.registry.get<ElevationComponent>(id)->grounded());
        }

        f.stage.leave();
        CHECK(f.at(f.player) == TestTeam::kPlayer); // on the rock, not pushed off it
        CHECK(f.registry.get<ElevationComponent>(f.player)->z == 16.f);
        CHECK(f.registry.get<ElevationComponent>(f.player)->grounded());
        CHECK(f.at(f.leader) == TestTeam::kLeader);
        CHECK(f.registry.get<ElevationComponent>(f.leader)->z == 30.f);
        CHECK(f.registry.get<ElevationComponent>(f.leader)->airborne());
    }

    TEST_CASE("a place with something on it: beside it, inside the field, on the ground")
    {
        Fixture f("battle_stage_obstacle");
        const EntityID tree = f.solid(TestTeam::kPlayerPlace);
        f.stage.enter(f.setup({f.leader}));
        CHECK(f.beside(f.player, TestTeam::kPlayerPlace, tree, 32.f));
        CHECK(f.bounds.area->containsBox(f.boxOf(f.player)));
    }

    TEST_CASE("forget: no edge and nothing to restore")
    {
        Fixture f("battle_stage_forget");
        const std::vector<EntityID> party = f.stage.makeParty(f.leader);
        f.stage.enter(f.setup(party));
        f.stage.forget();
        CHECK_FALSE(f.bounds.area.has_value());
        CHECK(f.bounds.fighters.empty());
        f.stage.leave();
        CHECK(f.at(f.player) == TestTeam::kPlayerPlace); // it would be gone with the map
        CHECK(f.registry.alive(party[1]));
    }

    TEST_CASE("someone who stopped existing meanwhile is left out of it, by enter and by leave")
    {
        for (const char *who : {"the player", "the leader", "a member"})
            for (const bool before : {true, false})
            {
                CAPTURE(std::string(who));
                CAPTURE(before);
                Fixture f("battle_stage_gone");
                const EntityID bystander = f.creature({700.f, 300.f});
                const std::vector<EntityID> party = f.stage.makeParty(f.leader);
                const std::string name = who;
                const EntityID gone = name == "the player" ? f.player : name == "the leader" ? f.leader : party[1];
                const auto destroy = [&]
                {
                    f.spatial.remove(gone);
                    f.registry.destroy(gone);
                };
                if (before)
                    destroy();
                f.stage.enter(f.setup(party));
                if (!before)
                    destroy();
                f.stage.bringIn(gone, TestTeam::kOpponentPlace);
                f.stage.takeOut(gone);
                f.registry.destroy(bystander);

                f.stage.leave();
                CHECK_FALSE(f.registry.alive(gone));
                if (gone != f.player)
                    CHECK(f.at(f.player) == TestTeam::kPlayer);
                if (gone != f.leader)
                    CHECK(f.at(f.leader) == TestTeam::kLeader);
                CHECK(f.awayCount() == 0);
                CHECK_FALSE(f.bounds.area.has_value());
            }
    }

    TEST_CASE("opponents from the world, not made: who waits is away meanwhile, and survivors keep their damage")
    {
        Fixture f("battle_stage_flock");
        const EntityID first = f.creature({700.f, 300.f}); // in the field itself, but no bystander
        const EntityID second = f.creature({300.f, 100.f});
        f.stage.enter(f.setup({first, second}));
        CHECK(f.at(first) == TestTeam::kOpponentPlace);
        CHECK(f.away(second));
        f.setHP(first, 5);
        f.stage.leave();
        CHECK(f.at(first) == Vec2f{700.f, 300.f});
        CHECK(f.at(second) == Vec2f{300.f, 100.f});
        CHECK(f.hp(first) == 5); // only a leader is healed
    }
}

} // namespace pokemon_rpg
