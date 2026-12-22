#pragma once

#include "engine/ecs/EntityID.h"

namespace engine { class Registry; }
namespace engine { class SpatialIndex; }

namespace pokemon_rpg
{
class INavigationQuery;

// ---------------------------------------------------------------------------
// Presence — takes an entity out of the world for a while and puts it back
// (docs/14_trainer_battle, D148). Meanwhile its PositionComponent is in an
// AwayComponent, and no system needs a check: each one that draws, moves, hits
// or triggers asks for a position. The entity keeps its id, HP, level, AI and
// place in its swarm.
//
// Both calls add and remove components, and leave may destroy entities: not
// inside an each, and pointers to components don't survive them. Nor inside a
// query of the index.
// ---------------------------------------------------------------------------
namespace Presence
{
    // `entity` is gone from the world at once, from the index too. A marker over
    // it (the "!") goes with it; a popup finishes where it was, as over one that
    // fainted. True if it left; nothing happens without a position (it is away
    // already, or dead). A dash must have ended (ActorAction::interrupt), or it
    // comes back where the dash was, not at its origin.
    bool leave(engine::Registry &registry, engine::SpatialIndex &spatial, engine::EntityID entity);

    // `entity` is back where it was. If it is solid and something is in its
    // way there by now, at its height: at the nearest free spot at most
    // `maxDistance` world px away on each axis (FreeSpot), or where it was if
    // there is none. Indexed at once, so the next one to come back sees it;
    // whoever else moved since the index was rebuilt must be re-indexed before.
    // Its triggers (every option of an InteractableComponent, a WarpComponent)
    // are unarmed, as at a spawn (D48): the player has to be away from them
    // first. True if it came back; nothing happens to one that isn't away.
    bool comeBack(engine::Registry &registry, engine::SpatialIndex &spatial, const INavigationQuery &navigation,
                  engine::EntityID entity, float maxDistance);
}

} // namespace pokemon_rpg
