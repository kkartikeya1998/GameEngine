#pragma once

namespace engine { class Registry; }

namespace pokemon_rpg
{
struct GameConfig;
class Random;

// Wandering AI for creatures. A pure system: every random choice comes from
// the injected Random, so the same seed gives the same wander path. A
// combatant (CombatantComponent, in a battle) doesn't wander: its state is
// kept as it was and resumes when the battle ends.
namespace CreatureAISystem
{
    constexpr float WANDER_RADIUS_TILES = 2.f;
    constexpr float ARRIVE_THRESHOLD = 2.f;
    constexpr float MOVING_TIMEOUT = 2.f;
    constexpr float JUMP_DURATION = 0.6f;
    constexpr float IDLE_TIMER_MIN = 2.f;
    constexpr float IDLE_TIMER_MAX_ADD = 2.f;
    constexpr float IDLE_AFTER_TIMEOUT = 0.5f;
    constexpr int JUMP_CHANCE_DENOMINATOR = 5;

    void update(engine::Registry &registry, const GameConfig &config, Random &random, float dt);

} // namespace CreatureAISystem

} // namespace pokemon_rpg
