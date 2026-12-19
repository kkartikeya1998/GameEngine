#pragma once

#include "engine/ecs/EntityID.h"

namespace engine { class Registry; }

namespace pokemon_rpg
{
struct BattleConfig;

// ---------------------------------------------------------------------------
// HitFlash — whoever was just hit is white for a moment (D190). Nothing keeps it:
// how white somebody is follows from how long they have been hurt, so a new hit
// starts it again, and it is gone with the Hurt, also when the battle ends. The
// picture of a beaten one (FaintEffect) flashes the same way. A player who is beaten
// has neither, so the blow that ends a battle that way shows no flash.
// ---------------------------------------------------------------------------
namespace HitFlash
{
    // 1 (a white silhouette) at the hit, falling evenly to 0 (its own colours) within
    // battle.hitFlash seconds, or battle.hurtTime if that is shorter. 0 for anybody
    // who isn't hurt. GameplayRenderer draws the larger of it and SpriteFlashComponent.
    float whiteOf(const engine::Registry &registry, engine::EntityID id, const BattleConfig &config);
}

} // namespace pokemon_rpg
