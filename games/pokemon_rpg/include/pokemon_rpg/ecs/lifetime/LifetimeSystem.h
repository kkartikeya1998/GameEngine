#pragma once
#include "engine/ecs/Registry.h"
#include "pokemon_rpg/ecs/lifetime/LifetimeComponent.h"

namespace pokemon_rpg
{
// Ticks down any entity carrying a LifetimeComponent and destroys it at zero.
// Generic on purpose (second-pressure already met: floating heal-amount
// popups today, dropped-item despawn / damage numbers are the obvious next
// uses) — but does nothing else. No fade, no callback; presentation-side
// systems that want a fade-out read remainingSeconds themselves.
namespace LifetimeSystem {

inline void update(engine::Registry &registry, float dt)
{
    // collect, not each: it snapshots the ids first, so destroy() mid-loop is safe.
    for (engine::EntityID id : registry.collect<LifetimeComponent>())
    {
        auto *lifetime = registry.get<LifetimeComponent>(id);
        lifetime->remainingSeconds -= dt;
        if (lifetime->remainingSeconds <= 0.f)
            registry.destroy(id);
    }
}

}

} // namespace pokemon_rpg
