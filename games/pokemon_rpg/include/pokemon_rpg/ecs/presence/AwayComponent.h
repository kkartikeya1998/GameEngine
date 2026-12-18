#pragma once

#include "engine/ecs/components/PositionComponent.h"

namespace pokemon_rpg
{
// On an entity that is away (docs/14_trainer_battle, D148): it exists, with its
// id and every other component, but has no PositionComponent, so nothing draws,
// moves, hits or triggers it. Holds the position meanwhile. Runtime only.
// Presence::leave and Presence::comeBack add and remove it.
struct AwayComponent
{
    engine::PositionComponent position; // where it comes back
};

} // namespace pokemon_rpg
