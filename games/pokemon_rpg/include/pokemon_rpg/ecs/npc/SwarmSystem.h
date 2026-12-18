#pragma once

#include <optional>

#include "engine/ecs/EntityID.h"
#include "engine/math/Vec2.h"

namespace engine { class Random; }
namespace engine { class Registry; }

namespace pokemon_rpg
{
struct GameConfig;

// ---------------------------------------------------------------------------
// SwarmSystem — decides where each swarm gathers (docs/12_swarm, D119) and
// whether it walks or flies (D124): the focus and the mode of its
// SwarmComponent. How a creature goes there is CreatureAISystem's,
// which runs next and reads them. Writes SwarmComponent only. Pure: every random
// choice comes from the injected Random.
// ---------------------------------------------------------------------------
namespace SwarmSystem
{
    // A leaderless swarm stays at a focus for a random time between these, in seconds (D120).
    constexpr float REST_MIN = 6.f;
    constexpr float REST_MAX = 10.f;

    // For every swarm: drops the creatures that are gone, passes the lead of a
    // dead leader to the next living member (D121), then sets the focus to the
    // leader's place, kept inside the territory (D120), and the mode to the
    // leader's (on foot once it lands). While the leader is in a battle
    // (CombatantComponent or ReserveComponent) both stay as they were.
    //
    // A leaderless swarm keeps its focus for its rest, REST_MIN to REST_MAX
    // seconds, then goes on to a tile near it (tileInTerritory). The first rest
    // starts in its first step. Its mode is first that of its first member that
    // can both walk and fly; each time the swarm goes on it changes with a
    // chance of 1 in CreatureAISystem::MODE_CHANGE_CHANCE_DENOMINATOR. Without
    // such a member nothing is rolled. Only a leaderless swarm with a member
    // draws from `random`.
    void update(engine::Registry &registry, const GameConfig &config, engine::Random &random, float dt);

    // Where a wanderer is or will be: its target while it walks, else its
    // position. In a battle, fighting or in reserve, it is its position, as its
    // wander state is on hold.
    // None without a position.
    std::optional<engine::Vec2f> placeOf(const engine::Registry &registry, engine::EntityID id);

    // The point of the territory of the swarm on entity `swarm` nearest to
    // `point`: `point` itself when it is inside, or when there is no such swarm.
    engine::Vec2f clampToTerritory(const engine::Registry &registry, engine::EntityID swarm, engine::Vec2f point);

    // The next place of a leader or of a leaderless swarm: the centre of a
    // random tile within CreatureAISystem::WANDER_RADIUS_TILES of the one
    // `from` is on (it can be that one), in the territory of the swarm on
    // entity `swarm`. If none of CreatureAISystem::TARGET_TRIES is in it, the
    // territory's point nearest to `from`.
    engine::Vec2f tileInTerritory(const engine::Registry &registry, const GameConfig &config, engine::Random &random,
                                  engine::EntityID swarm, engine::Vec2f from);
}

} // namespace pokemon_rpg
