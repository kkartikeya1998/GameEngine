#pragma once

#include <array>

#include "engine/input/Key.h"
#include "engine/input/WindowEvent.h"
#include "engine/math/Vec2.h"

// ---------------------------------------------------------------------------
// InputManager — answers raw physical-input questions only. It has no
// idea what "W" or "Escape" mean to the game; states decide that.
//
// Key state is built from window events (D35), so it is focus-aware and
// doesn't miss taps. Each frame Application calls beginFrame(), then
// handleEvent() for every pending window event, then updates the states:
//   - WasKeyPressed(k): a press of k arrived this frame (key repeats don't
//     count). True for exactly one frame per press.
//   - IsKeyDown(k): k is held, or was pressed this frame. A tap pressed and
//     released between two frames reads as down for that one frame.
//   - Losing focus releases every key, so keys typed into another window
//     never reach the game.
// ---------------------------------------------------------------------------
class InputManager
{
public:
    void beginFrame();
    void handleEvent(const WindowEvent &event);

    bool ShouldQuit() const { return shouldQuit_; }
    void RequestQuit() { shouldQuit_ = true; }

    bool IsKeyDown(Key key) const;
    bool WasKeyPressed(Key key) const;

    // Last mouse position seen in a MouseMoved event, in window pixels.
    Vec2f MousePosition() const { return mousePosition_; }

private:
    bool shouldQuit_ = false;

    std::array<bool, kKeyCount> held_{};          // physical state, from press/release events
    std::array<bool, kKeyCount> pressedFrame_{};  // a press arrived since beginFrame()

    Vec2f mousePosition_{};

    void releaseAll();
};
