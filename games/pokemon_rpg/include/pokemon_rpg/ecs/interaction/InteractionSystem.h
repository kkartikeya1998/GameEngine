#pragma once
#include "engine/ecs/EntityID.h"

namespace engine { class EventBus; }
namespace engine { class Registry; }

namespace pokemon_rpg
{
class SpatialIndex;
struct PlayerControlComponent;

namespace InteractionSystem
{

    // Requests the press options (the default trigger) of every interactable
    // in reach. Free-movement world: no tile grid, so "in reach" means the
    // player's collision box (inflated by a small margin) overlaps the
    // interactable's collision box — not a facing-direction point check.
    // Candidates are ordered nearest entity first: the smallest distance
    // between box centres, ties to the lower entity id (S29, D39); then each
    // entity's options in order (D53). Entities come from the spatial index;
    // overlap is checked against their current components.
    void update(engine::Registry &registry, const SpatialIndex &index, engine::EntityID player, engine::EventBus &events,
                       const PlayerControlComponent &control);

    // Touch options: the player walks into the entity's box.
    void updateTouch(engine::Registry &registry, engine::EntityID player, engine::EventBus &events);

    // Proximity options: the player comes within the option's radius of the
    // entity's box, which may be solid (B05, D53).
    void updateProximity(engine::Registry &registry, engine::EntityID player, engine::EventBus &events);
}

} // namespace pokemon_rpg
