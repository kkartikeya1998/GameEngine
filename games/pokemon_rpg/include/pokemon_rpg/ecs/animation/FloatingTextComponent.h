#pragma once
#include "engine/math/Vec2.h"
#include "engine/ecs/EntityID.h"

namespace pokemon_rpg
{
// Attaches a presentation-only entity (e.g. a "+10 HP" popup) to an owner
// entity so it can track the owner's position and animate independently
// of it. totalSeconds mirrors whatever duration the entity's
// LifetimeComponent was created with — kept here rather than added to
// LifetimeComponent itself so LifetimeComponent stays a generic countdown
// with no knowledge of fading.
struct FloatingTextComponent {
    engine::EntityID owner;
    engine::Vec2f baseOffset;   // offset from owner's position at spawn time
    float riseSpeed = 20.f;    // pixels/second drifted upward over totalSeconds
    float totalSeconds = 1.f;  // must match the LifetimeComponent this entity was given
    engine::Vec2f ownerPosition{0.f, 0.f}; // the owner's last known position, kept once the owner is gone
    bool fades = true;         // false: fully opaque until LifetimeSystem destroys it (a marker)

    FloatingTextComponent() = default;
    FloatingTextComponent(engine::EntityID owner, engine::Vec2f baseOffset, float riseSpeed, float totalSeconds)
        : owner(owner), baseOffset(baseOffset), riseSpeed(riseSpeed), totalSeconds(totalSeconds) {}
};

} // namespace pokemon_rpg
