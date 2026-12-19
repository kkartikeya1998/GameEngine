#include "pokemon_rpg/ecs/graphics/HitFlash.h"

#include <algorithm>
#include <optional>
#include <variant>

#include "engine/ecs/Registry.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/ecs/actor/ActionComponent.h"
#include "pokemon_rpg/ecs/graphics/FaintEffect.h"
#include "pokemon_rpg/ecs/lifetime/LifetimeComponent.h"

namespace pokemon_rpg
{
using engine::EntityID;
using engine::Registry;

namespace
{
    // Seconds since the hit; none for one who isn't hurt.
    std::optional<float> sinceHit(const Registry &registry, EntityID id, const BattleConfig &config)
    {
        if (const auto *action = registry.get<ActionComponent>(id))
            if (const auto *hurt = std::get_if<Hurt>(&action->state))
                return config.hurtTime - hurt->left;
        if (registry.has<FaintComponent>(id))
            if (const auto *lifetime = registry.get<LifetimeComponent>(id))
                return FaintEffect::seconds(config) - lifetime->remainingSeconds;
        return std::nullopt;
    }
}

float HitFlash::whiteOf(const Registry &registry, EntityID id, const BattleConfig &config)
{
    const float length = std::min(config.hitFlash, config.hurtTime);
    if (length <= 0.f)
        return 0.f;
    const std::optional<float> since = sinceHit(registry, id, config);
    return since ? std::clamp(1.f - *since / length, 0.f, 1.f) : 0.f;
}

} // namespace pokemon_rpg
