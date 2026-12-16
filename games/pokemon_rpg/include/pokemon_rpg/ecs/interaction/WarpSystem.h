#pragma once
#include "engine/ecs/Registry.h"
#include "pokemon_rpg/ecs/interaction/MapChange.h"

namespace pokemon_rpg
{
namespace WarpSystem
{
    // Asks `changeMap` for the warp's scene and spawn when the player's box
    // enters a warp's box (the enter rule of TriggerContact: a player who
    // arrived on a warp must leave it first). Of several entered in one step,
    // the lowest entity id wins, and only one change is asked for. While a
    // script runs (`scriptRunning`), an entered warp is ignored until the
    // player leaves it and comes back, so a warp never cuts a script short.
    void update(engine::Registry &registry, engine::EntityID player, bool scriptRunning, const MapChangeFn &changeMap);
}

} // namespace pokemon_rpg
