#pragma once
#include "engine/ecs/EntityID.h"

namespace engine { class Registry; }

namespace pokemon_rpg
{
// Who stops whom, and what can be stood on (docs/21_physics, D237). Rules only:
// whether two bodies overlap is CollisionQuery's question. Pure.
namespace BodyRules
{
    // A Pokemon, not a prop or an NPC like the fox: it has an ElevationComponent,
    // which only this function takes for a sign of it.
    bool isMover(const engine::Registry &registry, engine::EntityID id);

    // Whether the two pass through each other (D181): one is in the running battle,
    // the other a mover that isn't. The same whichever comes first.
    bool passEachOther(const engine::Registry &registry, engine::EntityID a, engine::EntityID b);

    // Whether its top, if it has one, can be stood on (D86): it is solid and no
    // mover, as nobody stands on a Pokemon.
    bool canStandOn(const engine::Registry &registry, engine::EntityID id);
}

} // namespace pokemon_rpg
