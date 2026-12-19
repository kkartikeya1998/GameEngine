#include "pokemon_rpg/ecs/animation/FloatingTextSystem.h"

#include <algorithm>
#include <string>
#include <utility>
#include "engine/ecs/Registry.h"
#include "pokemon_rpg/ecs/animation/FloatingTextComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "pokemon_rpg/ecs/graphics/TextRenderComponent.h"
#include "pokemon_rpg/ecs/lifetime/LifetimeComponent.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"

namespace pokemon_rpg
{
namespace FloatingTextSystem
{
namespace
{
    // How high `owner` is drawn above its position: its elevation's z, else 0.
    float heightOf(const engine::Registry &registry, engine::EntityID owner)
    {
        const auto *elevation = registry.get<ElevationComponent>(owner);
        return elevation ? elevation->z : 0.f;
    }
}

engine::EntityID spawn(engine::Registry &registry, engine::EntityID owner, engine::Vec2f ownerPosition, engine::Vec2f offset, std::string text,
                      engine::Color color, Style style)
{
    const engine::EntityID popup = registry.create();
    registry.add<engine::PositionComponent>(popup, ownerPosition.x + offset.x, ownerPosition.y + offset.y);
    registry.add<TextRenderComponent>(popup, std::move(text), color, style.characterSize,
                                      engine::RenderLayer::ScreenOverlay, true, style.edge, kPopupStretch);
    registry.add<LifetimeComponent>(popup, kPopupSeconds);
    registry.add<FloatingTextComponent>(popup, owner, offset, kPopupRiseSpeed, kPopupSeconds).ownerPosition =
        ownerPosition;
    return popup;
}

engine::EntityID spawnMarker(engine::Registry &registry, engine::EntityID owner, engine::Vec2f ownerPosition,
                             engine::Vec2f offset, std::string text, engine::Color color, float seconds)
{
    ownerPosition.y -= heightOf(registry, owner); // where the owner is drawn
    const engine::EntityID marker = registry.create();
    registry.add<engine::PositionComponent>(marker, ownerPosition.x + offset.x, ownerPosition.y + offset.y);
    registry.add<TextRenderComponent>(marker, std::move(text), color, kMarkerCharacterSize,
                                      engine::RenderLayer::ForegroundEffects, true);
    registry.add<LifetimeComponent>(marker, seconds);
    FloatingTextComponent &floating = registry.add<FloatingTextComponent>(marker, owner, offset, 0.f, seconds);
    floating.ownerPosition = ownerPosition;
    floating.fades = false;
    floating.followsHeight = true;
    return marker;
}

void removeMarkers(engine::Registry &registry, engine::EntityID owner)
{
    for (const engine::EntityID text : registry.collect<FloatingTextComponent>())
    {
        const auto *floating = registry.get<FloatingTextComponent>(text);
        if (floating->owner == owner && !floating->fades) // a popup fades
            registry.destroy(text);
    }
}

void update(engine::Registry &registry)
{
    registry.each<FloatingTextComponent, engine::PositionComponent, TextRenderComponent, LifetimeComponent>(
        [&registry](engine::EntityID, FloatingTextComponent &floating, engine::PositionComponent &pos,
                    TextRenderComponent &text, const LifetimeComponent &lifetime)
    {
        // Owner gone (a fainted wild creature) or away (Presence): rise and fade from where it was.
        if (const auto *ownerPos = registry.get<engine::PositionComponent>(floating.owner))
            floating.ownerPosition = {ownerPos->x, ownerPos->y - (floating.followsHeight
                                                                      ? heightOf(registry, floating.owner)
                                                                      : 0.f)};

        float elapsed = std::max(0.f, floating.totalSeconds - lifetime.remainingSeconds);

        pos.x = floating.ownerPosition.x + floating.baseOffset.x;
        pos.y = floating.ownerPosition.y + floating.baseOffset.y - (elapsed * floating.riseSpeed);

        if (!floating.fades)
            return;
        float fadeFraction = std::clamp(lifetime.remainingSeconds / floating.totalSeconds, 0.f, 1.f);
        text.color.a = static_cast<std::uint8_t>(255.f * fadeFraction);
    });
}
} // namespace FloatingTextSystem

} // namespace pokemon_rpg
