#include "pokemon_rpg/ecs/graphics/CatchEffect.h"

#include <algorithm>

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/PositionComponent.h"
#include "pokemon_rpg/ecs/graphics/Picture.h"
#include "pokemon_rpg/ecs/lifetime/LifetimeComponent.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"

namespace pokemon_rpg
{
using engine::EntityID;
using engine::PositionComponent;
using engine::Registry;
using engine::Vec2f;

EntityID CatchEffect::spawn(Registry &registry, EntityID caught, Vec2f into, float seconds)
{
    if (seconds <= 0.f)
        return engine::NullEntity;
    const EntityID id = Picture::of(registry, caught);
    if (id == engine::NullEntity)
        return id;
    registry.add<CaughtComponent>(id, CaughtComponent{into, seconds, Picture::footprintOf(registry, caught)});
    registry.add<LifetimeComponent>(id).remainingSeconds = seconds;
    return id;
}

std::optional<CatchEffect::Pose> CatchEffect::poseOf(const Registry &registry, EntityID id)
{
    const auto *caught = registry.get<CaughtComponent>(id);
    const auto *lifetime = registry.get<LifetimeComponent>(id);
    const auto *position = registry.get<PositionComponent>(id);
    if (!caught || !lifetime || !position)
        return std::nullopt;
    const auto *elevation = registry.get<ElevationComponent>(id);
    const float t = std::clamp(1.f - lifetime->remainingSeconds / caught->seconds, 0.f, 1.f);
    const float way = t * t;
    const Vec2f foot{position->x, position->y - (elevation ? elevation->z : 0.f)};
    return Pose{1.f - way, (caught->into - foot) * way};
}

} // namespace pokemon_rpg
