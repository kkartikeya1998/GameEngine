#pragma once
#include <string>
#include "engine/ecs/EntityID.h"
#include "engine/math/Vec2.h"
#include "engine/render/Color.h"
#include "pokemon_rpg/ecs/graphics/TextRenderComponent.h"

namespace engine { class Registry; }

namespace pokemon_rpg
{
/// @file
/// Popup text (damage numbers, "+N HP", etc.): it follows its owner's current
/// position (its last one once the owner is gone), drifts upward over its
/// lifetime, and fades out as LifetimeComponent::remainingSeconds runs down.
/// Reads LifetimeComponent but never writes it: LifetimeSystem destroys a text
/// when its time is up.

/// Spawning and animating popups.
namespace FloatingTextSystem {

/// A popup's lifetime, in seconds: every popup the game shows uses it.
inline constexpr float kPopupSeconds = 1.2f;
/// How fast a popup rises, in px/s.
inline constexpr float kPopupRiseSpeed = 30.f;
/// A popup's character size, in px, unless its Style has another.
inline constexpr unsigned int kPopupCharacterSize = 16;

/// How much wider than the font a popup is drawn: the UI font is narrow, and hard
/// to read at these sizes (the owner, effect_improvements EI04).
inline constexpr float kPopupStretch = 1.4f;

/// How a popup is written.
struct Style
{
    unsigned int characterSize = kPopupCharacterSize;
    TextEdge edge = TextEdge::Shadow;
};

/// Spawns a popup, centred, the middle of its top `offset` from `ownerPosition` (where `owner` is now; the
/// popup follows it while it lives, and stays put once it is gone), which
/// rises and fades for kPopupSeconds, then LifetimeSystem destroys it. It is
/// drawn over the rest of the world, health bars too (RenderLayer::ScreenOverlay).
/// Returns the new entity. Takes the position by value: the components it
/// adds may move the Position pool, so a reference into it would dangle.
engine::EntityID spawn(engine::Registry &registry, engine::EntityID owner, engine::Vec2f ownerPosition, engine::Vec2f offset, std::string text,
                      engine::Color color, Style style = {});

/// A marker's character size, in px.
inline constexpr unsigned int kMarkerCharacterSize = 28;

/// Spawns a marker (the "!" of an alert), centred, the middle of its top `offset` from `ownerPosition` raised
/// by the owner's elevation (its ElevationComponent's z, so it is over the
/// sprite, docs/10_height H04): it follows `owner` as a popup does, raised the
/// same way, but doesn't rise or fade, and LifetimeSystem destroys it after
/// `seconds`. Returns the new entity. A popup follows the owner's position on
/// the ground.
engine::EntityID spawnMarker(engine::Registry &registry, engine::EntityID owner, engine::Vec2f ownerPosition,
                             engine::Vec2f offset, std::string text, engine::Color color, float seconds);

/// Destroys every marker of `owner`: it marks someone who is there, and they
/// are leaving (Presence::leave). Their popups stay and finish where they were.
/// Destroys entities, so not inside an each.
void removeMarkers(engine::Registry &registry, engine::EntityID owner);

/// Moves and fades every popup for this frame. Reads and writes components only.
void update(engine::Registry &registry);

}

} // namespace pokemon_rpg
