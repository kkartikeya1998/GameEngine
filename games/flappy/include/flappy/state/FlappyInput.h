#pragma once

#include "engine/input/KeyBindings.h"

namespace flappy
{
// What the player asked for this frame. Every state reads the same keys
// (KeyBindings + ICommand from the engine); each decides what they mean.
struct FlappyIntent
{
    bool flap = false; // Space, Up, W (presses, not holds)
    bool back = false; // Escape: pause, resume or quit, depending on the state
};

namespace FlappyInput
{
    // Binds the default keys, all as presses.
    void bindDefaults(engine::KeyBindings<FlappyIntent> &bindings);
}

} // namespace flappy
