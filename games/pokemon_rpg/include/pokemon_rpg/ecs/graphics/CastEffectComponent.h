#pragma once
#include "engine/ecs/EntityID.h"

namespace pokemon_rpg
{
// On the one-shot of a move's "cast" effect: whose windup it shows. Runtime only;
// changed by MoveEffectSystem::updateCasts.
struct CastEffectComponent
{
    engine::EntityID user;
    bool released = false; // the windup ended by itself: it stays where it is and plays to its end
};

} // namespace pokemon_rpg
