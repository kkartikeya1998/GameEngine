#include "pokemon_rpg/ecs/movement/LocomotionRules.h"

#include "engine/ecs/Registry.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"

namespace pokemon_rpg
{
using engine::EntityID;
using engine::Registry;

namespace LocomotionRules
{
    LocomotionProfile profileOf(const OnFoot &) { return LocomotionProfile{}; }

    LocomotionProfile profileOf(const Flying &)
    {
        return LocomotionProfile{.passable = Traversal::Walking | Traversal::Flying,
                                 .jumpAllowed = false,
                                 .vertical = VerticalModel::Hover,
                                 .clips = LocomotionClips{"hover", "hover", "hover"}};
    }

    LocomotionProfile profileOf(const LocomotionMode &mode)
    {
        return std::visit([](const auto &alternative) { return profileOf(alternative); }, mode);
    }

    LocomotionProfile profileOf(const Registry &registry, EntityID id)
    {
        const auto *locomotion = registry.get<LocomotionComponent>(id);
        return locomotion ? profileOf(locomotion->mode) : profileOf(OnFoot{});
    }

    bool request(LocomotionComponent &locomotion, LocomotionKind kind, bool grounded)
    {
        if (!locomotion.modes.has(kind))
            return false;
        if (auto *flying = std::get_if<Flying>(&locomotion.mode))
        {
            flying->landing = kind == LocomotionKind::OnFoot; // lands, or calls a landing off
            return true;
        }
        if (kind == LocomotionKind::Flying)
        {
            if (!grounded)
                return false; // mid-jump: it takes off from the ground only
            locomotion.mode = Flying{};
        }
        return true;
    }

    void touchDown(LocomotionComponent &locomotion)
    {
        if (isLanding(&locomotion))
            locomotion.mode = OnFoot{};
    }

    bool isFlying(const LocomotionComponent *locomotion)
    {
        return locomotion && kindOf(locomotion->mode) == LocomotionKind::Flying;
    }

    bool isLanding(const LocomotionComponent *locomotion)
    {
        const auto *flying = locomotion ? std::get_if<Flying>(&locomotion->mode) : nullptr;
        return flying && flying->landing;
    }

    LocomotionKind goalOf(const LocomotionComponent &locomotion)
    {
        return isLanding(&locomotion) ? LocomotionKind::OnFoot : kindOf(locomotion.mode);
    }

    float hoverHeightOf(const Registry &registry, EntityID id, const VerticalMotion::Hover &hover)
    {
        if (isLanding(registry.get<LocomotionComponent>(id)))
            return 0.f;
        return registry.has<CombatantComponent>(id) ? hover.battleHeight : hover.height;
    }
}

} // namespace pokemon_rpg
