// Tests for SwarmQuery (docs/13_group_battle, D127): who of a swarm fights when
// a battle with one of its members starts, and in which order they join.
#include <doctest/doctest.h>

#include <optional>
#include <vector>

#include "pokemon_rpg/ecs/npc/SwarmQuery.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/physics/SpatialIndex.h"
#include "engine/utility/Random.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/ecs/health/HealthComponent.h"
#include "pokemon_rpg/ecs/npc/SwarmComponent.h"
#include "pokemon_rpg/ecs/npc/SwarmSystem.h"
#include "pokemon_rpg/ecs/presence/Presence.h"

namespace pokemon_rpg
{
using engine::EntityID;
using engine::NullEntity;
using engine::PositionComponent;
using engine::Random;
using engine::Registry;
using engine::SpatialIndex;
using engine::Vec2f;

namespace
{
    using Ids = std::vector<EntityID>;

    constexpr Vec2f kPlayer{100.f, 100.f};

    // A swarm that fights three at a time: a leader next to the player, and
    // members 40, 10, 30 and 20 px away from them.
    struct Flock
    {
        Registry registry;
        EntityID swarm = registry.create();
        EntityID leader = bird(1.f);
        Ids members{bird(40.f), bird(10.f), bird(30.f), bird(20.f)};

        Flock()
        {
            registry.add<PositionComponent>(swarm, kPlayer.x, kPlayer.y);
            auto &component = registry.add<SwarmComponent>(swarm);
            component.leader = leader;
            component.members = members;
            component.fightAtOnce = 3;
        }

        // In the swarm's name only: the constructor lists it.
        EntityID bird(float fromPlayer)
        {
            const EntityID id = registry.create();
            registry.add<PositionComponent>(id, kPlayer.x, kPlayer.y - fromPlayer);
            registry.add<HealthComponent>(id, 10, 10);
            registry.add<SwarmMemberComponent>(id, swarm);
            return id;
        }

        SwarmComponent &state() { return *registry.get<SwarmComponent>(swarm); }
        void faint(EntityID id) { registry.get<HealthComponent>(id)->currentHP = 0; }

        std::optional<SwarmParty> party(EntityID member) const
        {
            return SwarmQuery::partyOf(registry, member, kPlayer);
        }
        Ids order(EntityID member) const
        {
            const std::optional<SwarmParty> found = party(member);
            return found ? found->members : Ids{};
        }
    };
}

TEST_SUITE("SwarmQuery")
{
    TEST_CASE("the party joins starter first, then by distance to the player, the leader last (D127)")
    {
        Flock f;
        const Ids &m = f.members;
        const std::optional<SwarmParty> party = f.party(m[0]); // the farthest one started it
        REQUIRE(party.has_value());
        CHECK(party->members == Ids{m[0], m[1], m[3], m[2], f.leader}); // the leader is the nearest of all
        CHECK(party->atOnce == 3);
        CHECK(f.order(m[3]) == Ids{m[3], m[1], m[2], m[0], f.leader});
    }

    TEST_CASE("a leader that starts the battle is in first")
    {
        Flock f;
        const Ids &m = f.members;
        CHECK(f.order(f.leader) == Ids{f.leader, m[1], m[3], m[2], m[0]});
    }

    TEST_CASE("members as near as each other join in the swarm's order")
    {
        Flock f;
        for (EntityID id : f.members)
            f.registry.get<PositionComponent>(id)->y = kPlayer.y - 10.f;
        const Ids &m = f.members;
        CHECK(f.order(m[2]) == Ids{m[2], m[0], m[1], m[3], f.leader});
    }

    TEST_CASE("after a succession the new leader joins last (D121)")
    {
        Flock f;
        const Ids &m = f.members;
        f.registry.destroy(f.leader);
        CHECK(f.order(m[1]) == Ids{m[1], m[3], m[2], m[0]}); // also before the lead is passed on

        Random random{1};
        SwarmSystem::update(f.registry, GameConfig{}, random, 1.f / 60.f);
        REQUIRE(f.state().leader == m[0]);
        f.registry.get<PositionComponent>(m[0])->y = kPlayer.y; // now the nearest
        CHECK(f.order(m[1]) == Ids{m[1], m[3], m[2], m[0]});
    }

    TEST_CASE("a leaderless swarm joins by distance alone")
    {
        Flock f;
        f.state().leader = NullEntity;
        const Ids &m = f.members;
        CHECK(f.order(m[0]) == Ids{m[0], m[1], m[3], m[2]});
    }

    TEST_CASE("those without HP and those gone are left out, the leader too")
    {
        Flock f;
        const Ids &m = f.members;
        f.faint(m[1]);
        f.faint(f.leader);
        f.registry.destroy(m[2]);
        f.registry.remove<HealthComponent>(m[3]);
        CHECK(f.order(m[0]) == Ids{m[0]});
        CHECK_FALSE(f.party(m[1]).has_value()); // nor do they start one
        CHECK_FALSE(f.party(f.leader).has_value());
    }

    TEST_CASE("those who are away are left out, the leader too, and start no battle (D148)")
    {
        Flock f;
        const Ids &m = f.members;
        SpatialIndex spatial;
        REQUIRE(Presence::leave(f.registry, spatial, m[1]));
        CHECK(f.order(m[0]) == Ids{m[0], m[3], m[2], f.leader});
        CHECK_FALSE(f.party(m[1]).has_value());

        REQUIRE(Presence::leave(f.registry, spatial, f.leader));
        CHECK(f.order(m[0]) == Ids{m[0], m[3], m[2]});
        CHECK_FALSE(f.party(f.leader).has_value());
    }

    TEST_CASE("no party without a swarm, or from a swarm that doesn't fight together (D132)")
    {
        Flock f;
        const EntityID loner = f.bird(5.f);
        f.registry.remove<SwarmMemberComponent>(loner);
        CHECK_FALSE(f.party(loner).has_value());
        CHECK_FALSE(f.party(NullEntity).has_value());

        f.state().fightAtOnce.reset();
        CHECK_FALSE(f.party(f.members[0]).has_value());
        CHECK_FALSE(f.party(f.leader).has_value());

        f.state().fightAtOnce = 1;
        f.registry.destroy(f.swarm);
        CHECK_FALSE(f.party(f.members[0]).has_value());
    }
}

} // namespace pokemon_rpg
