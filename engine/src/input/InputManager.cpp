#include "engine/input/InputManager.h"

namespace engine
{
namespace
{
    // Unknown and out-of-range keys have no slot.
    bool hasSlot(Key key)
    {
        return key != Key::Unknown && static_cast<std::size_t>(key) < kKeyCount;
    }

    std::size_t slot(Key key) { return static_cast<std::size_t>(key); }

    bool hasSlot(MouseButton button)
    {
        return button != MouseButton::Unknown && static_cast<std::size_t>(button) < kMouseButtonCount;
    }

    std::size_t slot(MouseButton button) { return static_cast<std::size_t>(button); }
}

void InputManager::beginFrame()
{
    pressedFrame_.fill(false);
    pressedButtons_.fill(false);
}

void InputManager::handleEvent(const WindowEvent &event)
{
    if (event.is<WindowEvent::Closed>())
    {
        shouldQuit_ = true;
    }
    else if (const auto *pressed = event.getIf<WindowEvent::KeyPressed>())
    {
        if (!hasSlot(pressed->key))
            return;
        // A press while already held is an OS key repeat, not a new press.
        if (!held_[slot(pressed->key)])
            pressedFrame_[slot(pressed->key)] = true;
        held_[slot(pressed->key)] = true;
    }
    else if (const auto *released = event.getIf<WindowEvent::KeyReleased>())
    {
        if (hasSlot(released->key))
            held_[slot(released->key)] = false;
    }
    else if (const auto *clicked = event.getIf<WindowEvent::MousePressed>())
    {
        if (!hasSlot(clicked->button))
            return;
        if (!heldButtons_[slot(clicked->button)])
            pressedButtons_[slot(clicked->button)] = true;
        heldButtons_[slot(clicked->button)] = true;
    }
    else if (const auto *let = event.getIf<WindowEvent::MouseReleased>())
    {
        if (hasSlot(let->button))
            heldButtons_[slot(let->button)] = false;
    }
    else if (event.is<WindowEvent::FocusLost>())
    {
        // Releases for keys held now go to whichever window has focus, so
        // they would stay "held" here forever.
        releaseAll();
    }
    else if (const auto *moved = event.getIf<WindowEvent::MouseMoved>())
    {
        mousePosition_ = Vec2f(moved->position);
    }
    else if (const auto *resized = event.getIf<WindowEvent::Resized>())
    {
        setWindowSize(resized->size);
    }
    // FocusGained: nothing to track.
}

void InputManager::setWindowSize(Vec2u size)
{
    if (size.x == 0 || size.y == 0)
        return;
    windowSize_ = size;
}

void InputManager::releaseAll()
{
    held_.fill(false);
    pressedFrame_.fill(false);
    heldButtons_.fill(false);
    pressedButtons_.fill(false);
}

bool InputManager::isKeyDown(Key key) const
{
    return hasSlot(key) && (held_[slot(key)] || pressedFrame_[slot(key)]);
}

bool InputManager::wasKeyPressed(Key key) const
{
    return hasSlot(key) && pressedFrame_[slot(key)];
}

bool InputManager::isButtonDown(MouseButton button) const
{
    return hasSlot(button) && (heldButtons_[slot(button)] || pressedButtons_[slot(button)]);
}

bool InputManager::wasButtonPressed(MouseButton button) const
{
    return hasSlot(button) && pressedButtons_[slot(button)];
}

} // namespace engine
