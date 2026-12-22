#pragma once

#include "engine/ecs/EntityID.h"
#include "engine/math/AABB.h"

namespace engine { class AssetDatabase; }
namespace engine { class Registry; }

namespace pokemon_rpg
{
struct BattleConfig;

// ---------------------------------------------------------------------------
// FaintEffect — a beaten opponent is still seen for a moment (D176): hurt, then
// blinking, then gone. It has left the battle and the world by then, at once; what is
// seen is a picture of it: an entity with its look, position, facing and elevation,
// so its shadow too, and nothing else. It has no collider, so it is in nobody's way and can't
// be hit, and nothing moves it: one that fainted in the air stays there. It is
// a one-shot (OneShotComponent) with a LifetimeComponent, so it plays on where
// those do (GameSession::tickUnderOverlay) and a map change clears it. The battle's
// Ending waits for it (D186).
// ---------------------------------------------------------------------------

// Marks the picture. The renderers leave it out while it is hidden.
struct FaintComponent
{
    float blink = 0.f;      // s it is hidden, and then shown, at each blink
    engine::AABB footprint; // of the one it shows: its shadow's place and width
};

// The player's Pokemon has fainted and the next of its team is about to take its
// place (D231): the entity stays where it is and isn't drawn, as its picture is seen.
// BattleDirector adds and removes it.
struct DownComponent
{
};

namespace FaintEffect
{
    constexpr int kBlinks = 3;

    // From the faint until the picture is gone, in seconds: hurt for as long as a
    // hit hurts (battle.hurtTime), then kBlinks times hidden and shown.
    float seconds(const BattleConfig &config);

    // Makes the picture of `fainted` where it is now, with the clip "hurt", or "idle" if its set
    // has none (D108), or else the frame it has. Call it before the entity is
    // destroyed or away. NullEntity, and nothing is made, for one that isn't drawn.
    engine::EntityID spawn(engine::Registry &registry, const engine::AssetDatabase &assets, engine::EntityID fainted,
                           const BattleConfig &config);

    // Whether `id` isn't drawn: such a picture in the hidden part of a blink, by the life it has
    // left, or one that is down (DownComponent).
    bool isHidden(const engine::Registry &registry, engine::EntityID id);
}

} // namespace pokemon_rpg
