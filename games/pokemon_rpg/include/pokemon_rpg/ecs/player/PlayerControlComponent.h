#pragma once

namespace pokemon_rpg
{
// Marks the entity that takes the player's input ("playerControl"). The input
// itself is the session's ActorIntentComponent, which the PlayerIntent stage
// copies to the player's own (docs/11_actor_state, D95).
struct PlayerControlComponent
{
};

} // namespace pokemon_rpg
