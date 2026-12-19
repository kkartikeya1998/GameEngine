#include "pokemon_rpg/session/BattleAftermath.h"

#include "pokemon_rpg/ecs/battle/BurstSystem.h"
#include "pokemon_rpg/ecs/battle/ConeSystem.h"
#include "pokemon_rpg/ecs/battle/ProjectileSystem.h"
#include "pokemon_rpg/ecs/battle/WaveSystem.h"
#include "pokemon_rpg/ecs/graphics/MoveEffectSystem.h"

namespace pokemon_rpg
{
void BattleAftermath::endMoves(engine::Registry &registry, const engine::AssetDatabase &assets)
{
    MoveEffectSystem::updateCasts(registry, assets); // nobody winds up now: ends the unreleased ones
    WaveSystem::endAbandoned(registry);
    ProjectileSystem::endAbandoned(registry);
    BurstSystem::endAbandoned(registry);
    ConeSystem::endAbandoned(registry);
}

} // namespace pokemon_rpg
