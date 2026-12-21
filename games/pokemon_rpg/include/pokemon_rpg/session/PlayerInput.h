#pragma once

#include "pokemon_rpg/ecs/actor/ActorIntentComponent.h"

namespace pokemon_rpg
{
// ---------------------------------------------------------------------------
// PlayerInput — the player's controls until a fixed step has used them: the
// bridge from frames to fixed steps (D95). GameSession owns it, outside the
// registry, so it survives a map change's clear(). A state that only steers gets
// this and not the session (D197).
// ---------------------------------------------------------------------------
class PlayerInput
{
public:
    // This frame's controls. Move and sprint replace the last ones; presses are
    // kept until pending() is cleared of them, and a later attack or throw
    // replaces an earlier one. Nothing runs yet.
    void steer(const ActorIntentComponent &input);

    // What the next fixed step will do. For the session: its schedule copies it to
    // the player and then clears the presses, and a map change clears them too.
    ActorIntentComponent &pending() { return pending_; }

private:
    ActorIntentComponent pending_;
};

} // namespace pokemon_rpg
