#pragma once

#include <cstddef>
#include <optional>
#include <vector>

#include "engine/ecs/EntityID.h"
#include "engine/math/Vec2.h"

namespace engine { class Registry; }

namespace pokemon_rpg
{
// Who of a swarm fights, and how many of them at a time (SwarmQuery::partyOf).
struct SwarmParty
{
    std::vector<engine::EntityID> members; // in the order they join, the asked one first
    std::size_t atOnce = 1;
};

// Questions about swarms for other code (docs/13_group_battle, D136). Pure.
namespace SwarmQuery
{
    // Those who fight beside `member` when a battle with it starts (D127): `member`,
    // the swarm's others by their distance to `near` (world px; as near: in the
    // swarm's order), then the leader. Those without HP and those who are away
    // (no position: Presence) are left out. None when `member` is in no swarm,
    // its swarm doesn't fight together (D132), or `member` itself can't fight.
    std::optional<SwarmParty> partyOf(const engine::Registry &registry, engine::EntityID member, engine::Vec2f near);
}

} // namespace pokemon_rpg
