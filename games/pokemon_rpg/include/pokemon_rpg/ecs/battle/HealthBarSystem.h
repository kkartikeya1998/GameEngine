#pragma once
#include <algorithm>

#include "engine/ecs/Registry.h"
#include "pokemon_rpg/ecs/battle/HealthBarComponent.h"
#include "pokemon_rpg/ecs/health/HealthComponent.h"

namespace pokemon_rpg
{
// Eases every health bar's fill towards its entity's real HP (B07). The fill
// moves at a fixed rate, in bar fractions per second, and stops at the target,
// so a hit drains the bar smoothly and a heal fills it the same way. A bar on
// an entity without a HealthComponent is left as it is.
namespace HealthBarSystem
{
    // currentHP / maxHP in 0..1; 0 when maxHP isn't positive.
    inline float targetOf(const HealthComponent &health)
    {
        if (health.maxHP <= 0)
            return 0.f;
        return std::clamp(static_cast<float>(health.currentHP) / static_cast<float>(health.maxHP), 0.f, 1.f);
    }

    // `shown` moved towards `target` by at most rate · dt, never past it.
    inline float ease(float shown, float target, float rate, float dt)
    {
        const float step = rate * dt;
        return shown < target ? std::min(shown + step, target) : std::max(shown - step, target);
    }

    inline void update(engine::Registry &registry, float rate, float dt)
    {
        registry.each<HealthBarComponent, HealthComponent>(
            [&](engine::EntityID, HealthBarComponent &bar, const HealthComponent &health)
            { bar.shown = ease(bar.shown, targetOf(health), rate, dt); });
    }
}

} // namespace pokemon_rpg
