#include "pokemon_rpg/domain/health/HealthService.h"

#include <algorithm>
#include "engine/ecs/Registry.h"
#include "pokemon_rpg/ecs/health/HealthComponent.h"

namespace pokemon_rpg
{
using engine::EntityID;

int HealthService::damage(EntityID entity, int amount)
{
    auto *health = registry_.get<HealthComponent>(entity);
    if (!health)
        return 0;
    const int lost = std::min(std::max(amount, 0), health->currentHP);
    health->currentHP -= lost;
    return lost;
}

int HealthService::heal(EntityID entity, int amount)
{
    auto *health = registry_.get<HealthComponent>(entity);
    if (!health)
        return 0;
    const int restored = std::min(std::max(amount, 0), std::max(health->maxHP - health->currentHP, 0));
    health->currentHP += restored;
    return restored;
}

void HealthService::restore(EntityID entity)
{
    if (auto *health = registry_.get<HealthComponent>(entity))
        health->currentHP = health->maxHP;
}

void HealthService::setMax(EntityID entity, int max)
{
    auto *health = registry_.get<HealthComponent>(entity);
    if (!health)
        return;
    const int newMax = std::max(max, 1);
    const bool alive = health->currentHP > 0;
    const int current = std::clamp(health->currentHP + (newMax - health->maxHP), 0, newMax);
    health->maxHP = newMax;
    health->currentHP = alive ? std::max(current, 1) : 0;
}

} // namespace pokemon_rpg
