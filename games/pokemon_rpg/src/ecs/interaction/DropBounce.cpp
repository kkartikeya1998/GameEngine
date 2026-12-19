#include "pokemon_rpg/ecs/interaction/DropBounce.h"

#include "engine/ecs/Registry.h"
#include "pokemon_rpg/core/GameConfig.h"

namespace pokemon_rpg
{
using engine::EntityID;
using engine::Registry;

float DropBounce::heightAt(float age, const DropBounceConfig &config)
{
    float height = config.height;
    float airTime = config.airTime;
    for (int arc = 0; arc <= config.bounces; ++arc) // the first one isn't a bounce yet
    {
        if (age < airTime)
        {
            const float way = age / airTime;
            return 4.f * height * way * (1.f - way);
        }
        age -= airTime;
        airTime *= config.speedKept;
        height *= config.speedKept * config.speedKept; // one gravity: the height goes with the square of the time
    }
    return 0.f;
}

float DropBounce::seconds(const DropBounceConfig &config)
{
    float total = 0.f;
    float airTime = config.airTime;
    for (int arc = 0; arc <= config.bounces; ++arc)
    {
        total += airTime;
        airTime *= config.speedKept;
    }
    return total;
}

bool DropBounce::hasLanded(const DropBounceComponent &bounce, const DropBounceConfig &config)
{
    return bounce.age >= config.airTime;
}

void DropBounce::update(Registry &registry, const DropBounceConfig &config, float tileSize, float dt)
{
    const float end = seconds(config);
    for (const EntityID id : registry.collect<DropBounceComponent>()) // a copy: some lose theirs
    {
        DropBounceComponent &bounce = *registry.get<DropBounceComponent>(id);
        bounce.age += dt;
        bounce.z = heightAt(bounce.age, config) * tileSize;
        if (bounce.age >= end)
            registry.remove<DropBounceComponent>(id);
    }
}

} // namespace pokemon_rpg
