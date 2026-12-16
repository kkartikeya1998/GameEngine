#pragma once
#include <algorithm>
#include <string>
#include <utility>
#include "engine/ecs/Registry.h"
#include "pokemon_rpg/ecs/animation/FloatingTextComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "pokemon_rpg/ecs/graphics/TextRenderComponent.h"
#include "pokemon_rpg/ecs/lifetime/LifetimeComponent.h"

namespace pokemon_rpg
{
// Drives popup text (damage numbers, "+N HP", etc.): follows its owner's
// current position (its last one once the owner is gone), drifts upward
// over its lifetime, and fades out as LifetimeComponent::remainingSeconds
// runs down. Reads LifetimeComponent but never writes it — LifetimeSystem
// still owns destruction.
namespace FloatingTextSystem {

// A popup's timing and size: every popup the game shows uses these.
inline constexpr float kPopupSeconds = 1.2f;
inline constexpr float kPopupRiseSpeed = 30.f; // px/s
inline constexpr unsigned int kPopupCharacterSize = 16;

// Spawns a popup `offset` from `ownerPosition` (where `owner` is now; the
// popup follows it while it lives, and stays put once it is gone), which
// rises and fades for kPopupSeconds, then LifetimeSystem destroys it. Takes
// the position by value: the add calls below may move the Position pool.
inline engine::EntityID spawn(engine::Registry &registry, engine::EntityID owner, engine::Vec2f ownerPosition, engine::Vec2f offset, std::string text,
                      engine::Color color)
{
    const engine::EntityID popup = registry.create();
    registry.add<engine::PositionComponent>(popup, ownerPosition.x + offset.x, ownerPosition.y + offset.y);
    registry.add<TextRenderComponent>(popup, std::move(text), color, kPopupCharacterSize,
                                      engine::RenderLayer::ForegroundEffects);
    registry.add<LifetimeComponent>(popup, kPopupSeconds);
    registry.add<FloatingTextComponent>(popup, owner, offset, kPopupRiseSpeed, kPopupSeconds).ownerPosition =
        ownerPosition;
    return popup;
}

inline void update(engine::Registry &registry)
{
    registry.each<FloatingTextComponent, engine::PositionComponent, TextRenderComponent, LifetimeComponent>(
        [&registry](engine::EntityID, FloatingTextComponent &floating, engine::PositionComponent &pos,
                    TextRenderComponent &text, const LifetimeComponent &lifetime)
    {
        // Owner gone (a fainted wild creature): rise and fade from where it was.
        if (const auto *ownerPos = registry.get<engine::PositionComponent>(floating.owner))
            floating.ownerPosition = {ownerPos->x, ownerPos->y};

        float elapsed = std::max(0.f, floating.totalSeconds - lifetime.remainingSeconds);

        pos.x = floating.ownerPosition.x + floating.baseOffset.x;
        pos.y = floating.ownerPosition.y + floating.baseOffset.y - (elapsed * floating.riseSpeed);

        float fadeFraction = std::clamp(lifetime.remainingSeconds / floating.totalSeconds, 0.f, 1.f);
        text.color.a = static_cast<std::uint8_t>(255.f * fadeFraction);
    });
}

}

} // namespace pokemon_rpg
