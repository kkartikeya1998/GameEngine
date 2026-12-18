// KeyBindings: Hold and Press bindings over InputManager's event-built state (S25).

#include <doctest/doctest.h>

#include <memory>

#include "engine/input/KeyBindings.h"

namespace engine
{
namespace
{
    struct Ctx
    {
        int held = 0;
        int pressed = 0;
    };

    struct CountHeld : ICommand<Ctx>
    {
        void execute(Ctx &ctx) const override { ++ctx.held; }
    };

    struct CountPressed : ICommand<Ctx>
    {
        void execute(Ctx &ctx) const override { ++ctx.pressed; }
    };

    KeyBindings<Ctx> makeBindings()
    {
        KeyBindings<Ctx> bindings;
        bindings.bind(Key::A, std::make_shared<CountHeld>(), TriggerMode::Hold);
        bindings.bind(Key::B, std::make_shared<CountPressed>(), TriggerMode::Press);
        return bindings;
    }
}

TEST_CASE("KeyBindings: Hold fires every frame the key is down, Press only on the press frame")
{
    const KeyBindings<Ctx> bindings = makeBindings();
    InputManager input;

    input.beginFrame();
    input.handleEvent(WindowEvent::KeyPressed{Key::A});
    input.handleEvent(WindowEvent::KeyPressed{Key::B});
    Ctx first = bindings.poll(input);
    CHECK(first.held == 1);
    CHECK(first.pressed == 1);

    input.beginFrame();
    Ctx second = bindings.poll(input);
    CHECK(second.held == 1);
    CHECK(second.pressed == 0);
}

TEST_CASE("KeyBindings: a tap within one frame fires both Hold and Press bindings once")
{
    const KeyBindings<Ctx> bindings = makeBindings();
    InputManager input;

    input.beginFrame();
    for (Key key : {Key::A, Key::B})
    {
        input.handleEvent(WindowEvent::KeyPressed{key});
        input.handleEvent(WindowEvent::KeyReleased{key});
    }
    Ctx tapped = bindings.poll(input);
    CHECK(tapped.held == 1);
    CHECK(tapped.pressed == 1);

    input.beginFrame();
    Ctx after = bindings.poll(input);
    CHECK(after.held == 0);
    CHECK(after.pressed == 0);
}

TEST_CASE("KeyBindings: binding a key again replaces its command and mode")
{
    KeyBindings<Ctx> bindings = makeBindings();
    bindings.bind(Key::A, std::make_shared<CountPressed>(), TriggerMode::Press);
    InputManager input;

    input.beginFrame();
    input.handleEvent(WindowEvent::KeyPressed{Key::A});
    Ctx first = bindings.poll(input);
    CHECK(first.held == 0);
    CHECK(first.pressed == 1);

    input.beginFrame();
    Ctx second = bindings.poll(input);
    CHECK(second.pressed == 0);
}

TEST_CASE("KeyBindings: a mouse button triggers its command as a key does")
{
    KeyBindings<Ctx> bindings;
    bindings.bind(MouseButton::Right, std::make_shared<CountPressed>(), TriggerMode::Press);
    bindings.bind(MouseButton::Left, std::make_shared<CountHeld>());
    InputManager input;

    input.beginFrame();
    input.handleEvent(WindowEvent::MousePressed{MouseButton::Right});
    input.handleEvent(WindowEvent::MousePressed{MouseButton::Left});
    const Ctx first = bindings.poll(input);
    CHECK(first.pressed == 1);
    CHECK(first.held == 1);

    input.beginFrame();
    const Ctx second = bindings.poll(input);
    CHECK(second.pressed == 0);
    CHECK(second.held == 1);
}

} // namespace engine
