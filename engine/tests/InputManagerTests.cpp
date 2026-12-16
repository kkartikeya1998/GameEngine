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
    CHECK(input.WasKeyPressed(Key::W));
    CHECK(input.IsKeyDown(Key::W));
    CHECK_FALSE(input.IsKeyDown(Key::S));

    input.beginFrame();
    CHECK_FALSE(input.WasKeyPressed(Key::W));
    CHECK(input.IsKeyDown(Key::W));

    input.beginFrame();
    input.handleEvent(release(Key::W));
    CHECK_FALSE(input.WasKeyPressed(Key::W));
    CHECK_FALSE(input.IsKeyDown(Key::W));
}

TEST_CASE("InputManager: a tap pressed and released within one frame still registers for that frame")
{
    InputManager input;

    input.beginFrame();
    input.handleEvent(press(Key::E));
    input.handleEvent(release(Key::E));
    CHECK(input.WasKeyPressed(Key::E));
    CHECK(input.IsKeyDown(Key::E)); // Hold bindings see the tap too (owner, D35)

    input.beginFrame();
    CHECK_FALSE(input.WasKeyPressed(Key::E));
    CHECK_FALSE(input.IsKeyDown(Key::E));
}

TEST_CASE("InputManager: a repeated press while held is not a new press")
{
    InputManager input;

    input.beginFrame();
    input.handleEvent(press(Key::Space));
    input.beginFrame();
    input.handleEvent(press(Key::Space)); // OS key repeat
    CHECK_FALSE(input.WasKeyPressed(Key::Space));
    CHECK(input.IsKeyDown(Key::Space));
}

TEST_CASE("InputManager: losing focus releases every key")
{
    InputManager input;

    input.beginFrame();
    input.handleEvent(press(Key::D));
    input.handleEvent(press(Key::Escape));
    input.handleEvent(WindowEvent::FocusLost{});
    CHECK_FALSE(input.IsKeyDown(Key::D));
    CHECK_FALSE(input.WasKeyPressed(Key::Escape));

    // Back in focus: the release went to another window, the key isn't stuck.
    input.beginFrame();
    input.handleEvent(WindowEvent::FocusGained{});
    CHECK_FALSE(input.IsKeyDown(Key::D));

    // Pressing it again is a fresh press.
    input.beginFrame();
    input.handleEvent(press(Key::D));
    CHECK(input.WasKeyPressed(Key::D));
}

TEST_CASE("InputManager: unknown keys are ignored")
{
    InputManager input;

    input.beginFrame();
    input.handleEvent(press(Key::Unknown));
    input.handleEvent(press(Key::Count));
    CHECK_FALSE(input.WasKeyPressed(Key::Unknown));
    CHECK_FALSE(input.IsKeyDown(Key::Unknown));
    CHECK_FALSE(input.IsKeyDown(Key::Count));
}

TEST_CASE("InputManager: a close event or RequestQuit asks to quit")
{
    InputManager closed;
    CHECK_FALSE(closed.ShouldQuit());
    closed.handleEvent(WindowEvent::Closed{});
    CHECK(closed.ShouldQuit());

    InputManager requested;
    requested.RequestQuit();
    CHECK(requested.ShouldQuit());
}

TEST_CASE("InputManager: the mouse position follows mouse move events")
{
    InputManager input;
    CHECK(input.MousePosition() == Vec2f{0.f, 0.f});

    input.handleEvent(WindowEvent::MouseMoved{Vec2i{120, 45}});
    CHECK(input.MousePosition() == Vec2f{120.f, 45.f});
}

TEST_CASE("InputManager: the window size is the given size until a resize event changes it")
{
    InputManager input;
    CHECK(input.WindowSize() == Vec2u{0u, 0u});

    input.setWindowSize(Vec2u{1280u, 720u});
    CHECK(input.WindowSize() == Vec2u{1280u, 720u});

    input.handleEvent(WindowEvent::Resized{Vec2u{1920u, 1080u}});
    CHECK(input.WindowSize() == Vec2u{1920u, 1080u});
}

TEST_CASE("InputManager: a resize to a zero side (a minimized window) keeps the last size")
{
    InputManager input;
    input.setWindowSize(Vec2u{1280u, 720u});

    input.handleEvent(WindowEvent::Resized{Vec2u{0u, 0u}});
    input.handleEvent(WindowEvent::Resized{Vec2u{800u, 0u}});
    input.setWindowSize(Vec2u{0u, 600u});
    CHECK(input.WindowSize() == Vec2u{1280u, 720u});
}

} // namespace engine
