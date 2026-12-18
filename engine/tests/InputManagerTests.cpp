// InputManager: key state built from window events (S25, D35).

#include <doctest/doctest.h>

#include "engine/input/InputManager.h"

namespace engine
{
namespace
{
    WindowEvent press(Key key) { return WindowEvent::KeyPressed{key}; }
    WindowEvent release(Key key) { return WindowEvent::KeyReleased{key}; }
}

TEST_CASE("InputManager: a held key is pressed for one frame and down until released")
{
    InputManager input;

    input.beginFrame();
    input.handleEvent(press(Key::W));
    CHECK(input.wasKeyPressed(Key::W));
    CHECK(input.isKeyDown(Key::W));
    CHECK_FALSE(input.isKeyDown(Key::S));

    input.beginFrame();
    CHECK_FALSE(input.wasKeyPressed(Key::W));
    CHECK(input.isKeyDown(Key::W));

    input.beginFrame();
    input.handleEvent(release(Key::W));
    CHECK_FALSE(input.wasKeyPressed(Key::W));
    CHECK_FALSE(input.isKeyDown(Key::W));
}

TEST_CASE("InputManager: a tap pressed and released within one frame still registers for that frame")
{
    InputManager input;

    input.beginFrame();
    input.handleEvent(press(Key::E));
    input.handleEvent(release(Key::E));
    CHECK(input.wasKeyPressed(Key::E));
    CHECK(input.isKeyDown(Key::E)); // Hold bindings see the tap too (owner, D35)

    input.beginFrame();
    CHECK_FALSE(input.wasKeyPressed(Key::E));
    CHECK_FALSE(input.isKeyDown(Key::E));
}

TEST_CASE("InputManager: a repeated press while held is not a new press")
{
    InputManager input;

    input.beginFrame();
    input.handleEvent(press(Key::Space));
    input.beginFrame();
    input.handleEvent(press(Key::Space)); // OS key repeat
    CHECK_FALSE(input.wasKeyPressed(Key::Space));
    CHECK(input.isKeyDown(Key::Space));
}

TEST_CASE("InputManager: losing focus releases every key")
{
    InputManager input;

    input.beginFrame();
    input.handleEvent(press(Key::D));
    input.handleEvent(press(Key::Escape));
    input.handleEvent(WindowEvent::FocusLost{});
    CHECK_FALSE(input.isKeyDown(Key::D));
    CHECK_FALSE(input.wasKeyPressed(Key::Escape));

    // Back in focus: the release went to another window, the key isn't stuck.
    input.beginFrame();
    input.handleEvent(WindowEvent::FocusGained{});
    CHECK_FALSE(input.isKeyDown(Key::D));

    // Pressing it again is a fresh press.
    input.beginFrame();
    input.handleEvent(press(Key::D));
    CHECK(input.wasKeyPressed(Key::D));
}

TEST_CASE("InputManager: unknown keys are ignored")
{
    InputManager input;

    input.beginFrame();
    input.handleEvent(press(Key::Unknown));
    input.handleEvent(press(Key::Count));
    CHECK_FALSE(input.wasKeyPressed(Key::Unknown));
    CHECK_FALSE(input.isKeyDown(Key::Unknown));
    CHECK_FALSE(input.isKeyDown(Key::Count));
}

TEST_CASE("InputManager: a close event or requestQuit asks to quit")
{
    InputManager closed;
    CHECK_FALSE(closed.shouldQuit());
    closed.handleEvent(WindowEvent::Closed{});
    CHECK(closed.shouldQuit());

    InputManager requested;
    requested.requestQuit();
    CHECK(requested.shouldQuit());
}

TEST_CASE("InputManager: a mouse button is pressed for one frame, down until released, and let go with the focus")
{
    InputManager input;
    input.beginFrame();
    input.handleEvent(WindowEvent::MousePressed{MouseButton::Right});
    input.handleEvent(WindowEvent::MousePressed{MouseButton::Unknown});
    CHECK(input.wasButtonPressed(MouseButton::Right));
    CHECK(input.isButtonDown(MouseButton::Right));
    CHECK_FALSE(input.isButtonDown(MouseButton::Left));
    CHECK_FALSE(input.isButtonDown(MouseButton::Unknown));

    input.beginFrame();
    CHECK_FALSE(input.wasButtonPressed(MouseButton::Right));
    CHECK(input.isButtonDown(MouseButton::Right));

    input.handleEvent(WindowEvent::MouseReleased{MouseButton::Right});
    CHECK_FALSE(input.isButtonDown(MouseButton::Right));

    input.handleEvent(WindowEvent::MousePressed{MouseButton::Left});
    input.handleEvent(WindowEvent::FocusLost{});
    CHECK_FALSE(input.isButtonDown(MouseButton::Left));
    CHECK_FALSE(input.wasButtonPressed(MouseButton::Left));
}

TEST_CASE("InputManager: the mouse position follows mouse move events")
{
    InputManager input;
    CHECK(input.mousePosition() == Vec2f{0.f, 0.f});

    input.handleEvent(WindowEvent::MouseMoved{Vec2i{120, 45}});
    CHECK(input.mousePosition() == Vec2f{120.f, 45.f});
}

TEST_CASE("InputManager: the window size is the given size until a resize event changes it")
{
    InputManager input;
    CHECK(input.windowSize() == Vec2u{0u, 0u});

    input.setWindowSize(Vec2u{1280u, 720u});
    CHECK(input.windowSize() == Vec2u{1280u, 720u});

    input.handleEvent(WindowEvent::Resized{Vec2u{1920u, 1080u}});
    CHECK(input.windowSize() == Vec2u{1920u, 1080u});
}

TEST_CASE("InputManager: a resize to a zero side (a minimized window) keeps the last size")
{
    InputManager input;
    input.setWindowSize(Vec2u{1280u, 720u});

    input.handleEvent(WindowEvent::Resized{Vec2u{0u, 0u}});
    input.handleEvent(WindowEvent::Resized{Vec2u{800u, 0u}});
    input.setWindowSize(Vec2u{0u, 600u});
    CHECK(input.windowSize() == Vec2u{1280u, 720u});
}

} // namespace engine
