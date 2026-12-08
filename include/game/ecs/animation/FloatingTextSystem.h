#pragma once
#include <algorithm>
#include "engine/ecs/Registry.h"
#include "game/ecs/animation/FloatingTextComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "game/ecs/graphics/TextRenderComponent.h"
#include "game/ecs/lifetime/LifetimeComponent.h"

// Drives popup text (damage numbers, "+N HP", etc.): follows its owner's
// current position, drifts upward over its lifetime, and fades out as
// LifetimeComponent::remainingSeconds runs down. Reads LifetimeComponent
// but never writes it — LifetimeSystem still owns destruction.
namespace FloatingTextSystem {

inline void update(Registry &registry)
{
    registry.each<FloatingTextComponent, PositionComponent, TextRenderComponent, LifetimeComponent>(
        [&registry](EntityID, const FloatingTextComponent &floating, PositionComponent &pos,
                    TextRenderComponent &text, const LifetimeComponent &lifetime)
    {
        const auto *ownerPos = registry.get<PositionComponent>(floating.owner);
        if (!ownerPos)
            return; // owner gone — leave the popup at its last position rather than guessing

        float elapsed = std::max(0.f, floating.totalSeconds - lifetime.remainingSeconds);

        pos.x = ownerPos->x + floating.baseOffset.x;
        pos.y = ownerPos->y + floating.baseOffset.y - (elapsed * floating.riseSpeed);

        float fadeFraction = std::clamp(lifetime.remainingSeconds / floating.totalSeconds, 0.f, 1.f);
        text.color.a = static_cast<std::uint8_t>(255.f * fadeFraction);
    });
}

}