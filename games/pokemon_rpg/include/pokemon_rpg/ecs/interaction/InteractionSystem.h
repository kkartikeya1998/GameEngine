#pragma once
#include "engine/ecs/EntityID.h"

namespace engine { class EventBus; }
namespace engine { class Registry; }
namespace engine { class SpatialIndex; }

namespace pokemon_rpg
{

/// @file
/// Interaction detection: which interactables the player reaches, presses or
/// walks into. It only asks: each function publishes InteractionRequested
/// (events/InteractionEvents.h), and the InteractionDirector decides what runs.
/// A candidate's menu label is "<name>: <label>", the label falling back to
/// the interaction id and the name left out when empty.

/// The three ways an interaction is requested: a press, a touch, coming near.
namespace InteractionSystem
{
    /// Requests the press options (the default trigger) of every interactable
    /// in reach, if the player's ActorIntentComponent asks to `interact`
    /// (a player without one doesn't interact). Free-movement world: no tile
    /// grid, so "in reach" means the player's collision box (inflated by a
    /// small margin) overlaps the interactable's collision box, not a
    /// facing-direction point check. Candidates are ordered nearest entity
    /// first: the smallest distance between box centres, ties to the lower
    /// entity id (S29, D39); then each entity's options in order (D53).
    /// Entities come from `index`; overlap is checked against their current
    /// components. Nothing is published if the player has no position or
    /// collision box, or nothing is in reach. Publishes after the query, so
    /// handlers may change the registry.
    void update(engine::Registry &registry, const engine::SpatialIndex &index, engine::EntityID player,
                engine::EventBus &events);

    /// Touch options: publishes InteractionRequested with one candidate when
    /// the player's box enters the entity's box. The enter rule of
    /// TriggerContact applies per option (a player who arrived inside must
    /// leave first). Of several entered in one step, the lowest entity id
    /// wins, and of its options the first. A request while a script runs is
    /// dropped by the director, as a press is; the player has to leave and
    /// come back (D48). Updates each option's TriggerContact.
    void updateTouch(engine::Registry &registry, engine::EntityID player, engine::EventBus &events);

    /// Proximity options: as updateTouch, but the zone is the entity's box
    /// inflated by the option's radius, and the box may be solid (B05, D53).
    void updateProximity(engine::Registry &registry, engine::EntityID player, engine::EventBus &events);
}

} // namespace pokemon_rpg
