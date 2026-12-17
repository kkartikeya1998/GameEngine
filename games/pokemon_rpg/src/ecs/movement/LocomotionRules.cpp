#include "pokemon_rpg/ecs/movement/LocomotionRules.h"

#include "engine/ecs/Registry.h"

namespace pokemon_rpg
{
using engine::EntityID;
using engine::Registry;

namespace LocomotionRules
{
    LocomotionProfile profileOf(const OnFoot &) { return LocomotionProfile{}; }

    LocomotionProfile profileOf(const LocomotionMode &mode)
    {
        return std::visit([](const auto &alternative) { return profileOf(alternative); }, mode);
    }

    LocomotionProfile profileOf(const Registry &registry, EntityID id)
    {
        const auto *locomotion = registry.get<LocomotionComponent>(id);
        return locomotion ? profileOf(locomotion->mode) : profileOf(OnFoot{});
    }
}

} // namespace pokemon_rpg
