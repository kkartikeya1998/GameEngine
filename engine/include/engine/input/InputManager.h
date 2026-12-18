#pragma once

#include <array>

#include "engine/input/Key.h"
#include "engine/input/MouseButton.h"
#include "engine/input/WindowEvent.h"
#include "engine/math/Vec2.h"

namespace engine
{
// ---------------------------------------------------------------------------
// InputManager — answers raw physical-input questions only. It has no
// idea what "W" or "Escape" mean to the game; states decide that.
//
// Key state is built from window events (D35), so it is focus-aware and
// doesn't miss taps. Each frame Application calls beginFrame(), then
// handleEvent() for every pending window event, then updates the states:
//   - wasKeyPressed(k): a press of k arrived this frame (key repeats don't
//     count). True for exactly one frame per press.
//   - isKeyDown(k): k is held, or was pressed this frame. A tap pressed and
//     released between two frames reads as down for that one frame.
//   - isButtonDown and wasButtonPressed answer the same for a mouse button.
//   - Losing focus releases every key and button, so keys typed into another window
//     never reach the game.
// ---------------------------------------------------------------------------
class InputManager
{
public:
    void beginFrame();
    void handleEvent(const WindowEvent &event);

    bool shouldQuit() const { return shouldQuit_; }
    void requestQuit() { shouldQuit_ = true; }

    bool isKeyDown(Key key) const;
    bool wasKeyPressed(Key key) const;
    bool isButtonDown(MouseButton button) const;
    bool wasButtonPressed(MouseButton button) const;

    // Last mouse position seen in a MouseMoved event, in window pixels.
    Vec2f mousePosition() const { return mousePosition_; }

    // The window's size in pixels: the last Resized event, else what
    // setWindowSize was given (Application passes the size it created the
    // window with). A zero width or height (a minimized window) is ignored.
    // With mousePosition and the camera view, windowToWorld (CameraView.h)
    // gives the world point under the mouse.
    Vec2u windowSize() const { return windowSize_; }
    void setWindowSize(Vec2u size);

private:
    bool shouldQuit_ = false;

    std::array<bool, kKeyCount> held_{};          // physical state, from press/release events
    std::array<bool, kKeyCount> pressedFrame_{};  // a press arrived since beginFrame()
    std::array<bool, kMouseButtonCount> heldButtons_{};
    std::array<bool, kMouseButtonCount> pressedButtons_{};

    Vec2f mousePosition_{};
    Vec2u windowSize_{};

    void releaseAll();
};

} // namespace engine
