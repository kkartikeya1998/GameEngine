#pragma once
#include <string>
#include "engine/ecs/EntityID.h"
#include "engine/math/Vec2.h"
#include "engine/render/Color.h"

namespace engine { class Registry; }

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
engine::EntityID spawn(engine::Registry &registry, engine::EntityID owner, engine::Vec2f ownerPosition, engine::Vec2f offset, std::string text,
                      engine::Color color);

void update(engine::Registry &registry);

}

} // namespace pokemon_rpg
