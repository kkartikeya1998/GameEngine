#pragma once

#include <cstddef>
#include <optional>
#include <vector>

#include "engine/ecs/EntityID.h"
#include "engine/math/Vec2.h"
#include "pokemon_rpg/ecs/movement/LocomotionComponent.h"

namespace pokemon_rpg
{
// A swarm (docs/12_swarm): wanderers that stay together, with or without a
// leader. On an entity of its own, placed by the map (D118); its position is
// the centre of the swarm's territory, a box of `roam` to each side. The
// "swarm" definition sets the tuning; SceneSpawner fills in the ids once the
// scene's entities exist. Distances are world px.
struct SwarmComponent
{
    engine::EntityID leader;               // NullEntity: leaderless, or nobody is left
    std::vector<engine::EntityID> members; // without the leader; the first takes over its lead (D121)
    float spread = 0.f;                    // how far from the focus a member may go
    float spacing = 0.f;                   // the room between two members' places
    engine::Vec2f roam{0.f, 0.f};
    engine::Vec2f focus{0.f, 0.f}; // the point the swarm gathers around; written by SwarmSystem
    // Leaderless: seconds until the next focus, written by SwarmSystem; none before its first step.
    std::optional<float> rest;
    // How the swarm travels (D124), written by SwarmSystem: a member that may
    // asks for it. None: no member of a leaderless swarm can both walk and fly.
    std::optional<LocomotionKind> mode;
    // A battle with one is a battle with all, this many of them at a time
    // (D127, D132; SwarmQuery::partyOf). None: they fight one by one.
    std::optional<std::size_t> fightAtOnce;
};

// On the leader and every member of a swarm: the swarm's entity.
struct SwarmMemberComponent
{
    engine::EntityID swarm;
};

} // namespace pokemon_rpg
