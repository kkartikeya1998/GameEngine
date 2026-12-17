#pragma once
#include "engine/ecs/EntityID.h"
#include "engine/math/Rect.h"
#include "engine/math/Vec2.h"

namespace engine { class Registry; }
namespace engine { class RenderSystem; }

namespace pokemon_rpg
{
struct AimMarkerConfig;

// Draws the marker at the player's aim (B10, docs/05_battle/ARCHITECTURE §9):
// while `player` has a CombatantComponent, one rect of the configured size and
// colour centred on the aim point; nothing otherwise. World pass, on
// RenderLayer::ForegroundEffects, so it draws over every character.
// The rect is a pure function so it can be tested without a renderer.
namespace AimMarkerRenderer
{
    // The marker's rect: config.width x config.height, centred on `aim`.
    engine::FloatRect markerRect(engine::Vec2f aim, const AimMarkerConfig &config);

    // Submits the marker at `aim` (world px) if `player` is a combatant.
    void submit(engine::RenderSystem &renderSystem, const engine::Registry &registry, engine::EntityID player, engine::Vec2f aim,
                const AimMarkerConfig &config);
}

} // namespace pokemon_rpg
