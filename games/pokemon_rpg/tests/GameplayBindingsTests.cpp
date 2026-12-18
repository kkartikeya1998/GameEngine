// GameplayBindings: the default gameplay keymap fills GameplayIntent (S25, D35).

#include <doctest/doctest.h>

#include <cstddef>
#include <initializer_list>
#include <memory>

#include "engine/input/InputManager.h"
#include "pokemon_rpg/state/GameplayBindings.h"
#include "pokemon_rpg/state/GameplayCommands.h"

namespace pokemon_rpg
{
using engine::InputManager;
using engine::Key;
using engine::KeyBindings;
using engine::MouseButton;
using engine::TriggerMode;
using engine::Vec2f;
using engine::WindowEvent;

namespace
{
    // One frame in which each key is pressed (and held).
    GameplayIntent pollWith(std::initializer_list<Key> keys)
    {
        const KeyBindings<GameplayIntent> bindings = GameplayBindings::makeDefault();
        InputManager input;
        input.beginFrame();
        for (Key key : keys)
            input.handleEvent(WindowEvent::KeyPressed{key});
        return bindings.poll(input);
    }
}

TEST_CASE("GameplayBindings: Escape opens pause and I opens the inventory")
{
    const GameplayIntent escape = pollWith({Key::Escape});
    CHECK(escape.openPause);
    CHECK_FALSE(escape.openInventory);

    const GameplayIntent inventory = pollWith({Key::I});
    CHECK(inventory.openInventory);
    CHECK_FALSE(inventory.openPause);

    const GameplayIntent none = pollWith({});
    CHECK_FALSE(none.openPause);
    CHECK_FALSE(none.openInventory);
    CHECK_FALSE(none.cycleDebugMap);
}

TEST_CASE("GameplayBindings: movement, sprint, jump and interact fill the control intent")
{
    const GameplayIntent intent = pollWith({Key::W, Key::D, Key::LShift, Key::Space, Key::E});
    CHECK(intent.control.move == Vec2f{1.f, -1.f});
    CHECK(intent.control.sprint);
    CHECK(intent.control.jump);
    CHECK(intent.control.interact);
    CHECK_FALSE(intent.openPause);

    const GameplayIntent arrows = pollWith({Key::Down, Key::Left});
    CHECK(arrows.control.move == Vec2f{-1.f, 1.f});
}

TEST_CASE("GameplayBindings: holding Space requests one jump, in the frame it goes down")
{
    const KeyBindings<GameplayIntent> bindings = GameplayBindings::makeDefault();
    InputManager input;
    input.beginFrame();
    input.handleEvent(WindowEvent::KeyPressed{Key::Space});
    CHECK(bindings.poll(input).control.jump);
    for (int frame = 0; frame < 3; ++frame) // still held
    {
        input.beginFrame();
        CHECK_FALSE(bindings.poll(input).control.jump);
    }
}

TEST_CASE("GameplayBindings: F5 cycles the debug map only in Debug builds")
{
    const GameplayIntent intent = pollWith({Key::F5});
#ifdef ENGINE_DEBUG
    CHECK(intent.cycleDebugMap);
#else
    CHECK_FALSE(intent.cycleDebugMap);
#endif
}

TEST_CASE("GameplayBindings: F7 levels the player up only in Debug builds")
{
    const GameplayIntent intent = pollWith({Key::F7});
#ifdef ENGINE_DEBUG
    CHECK(intent.debugLevelUp);
#else
    CHECK_FALSE(intent.debugLevelUp);
#endif
    CHECK_FALSE(pollWith({}).debugLevelUp);
}

TEST_CASE("GameplayBindings: F8 teaches the player the projectile moves only in Debug builds")
{
    const GameplayIntent intent = pollWith({Key::F8});
#ifdef ENGINE_DEBUG
    CHECK(intent.debugTeachMoves);
#else
    CHECK_FALSE(intent.debugTeachMoves);
#endif
    CHECK_FALSE(pollWith({}).debugTeachMoves);
}

TEST_CASE("GameplayBindings: F6 is bound to nothing")
{
    const GameplayIntent intent = pollWith({Key::F6});
    CHECK_FALSE(intent.cycleDebugMap);
    CHECK_FALSE(intent.openPause);
    CHECK_FALSE(intent.openInventory);
    CHECK_FALSE(intent.control.attack.has_value());
    CHECK_FALSE(intent.control.interact);
}

TEST_CASE("GameplayBindings: pause can be bound to another key")
{
    KeyBindings<GameplayIntent> bindings = GameplayBindings::makeDefault();
    bindings.bind(Key::P, std::make_shared<OpenPauseCommand>(), TriggerMode::Press);
    InputManager input;
    input.beginFrame();
    input.handleEvent(WindowEvent::KeyPressed{Key::P});
    CHECK(bindings.poll(input).openPause);
}

TEST_CASE("GameplayBindings: keys 1 to 4 request an attack with move slots 0 to 3")
{
    const Key keys[] = {Key::Num1, Key::Num2, Key::Num3, Key::Num4};
    for (std::size_t slot = 0; slot < 4; ++slot)
    {
        CAPTURE(slot);
        const GameplayIntent intent = pollWith({keys[slot]});
        REQUIRE(intent.control.attack.has_value());
        CHECK(intent.control.attack->slot == slot);
    }
    CHECK_FALSE(pollWith({}).control.attack.has_value());
    CHECK_FALSE(pollWith({Key::Num5}).control.attack.has_value());
}

TEST_CASE("GameplayBindings: a right click asks for the last used move, once")
{
    const KeyBindings<GameplayIntent> bindings = GameplayBindings::makeDefault();
    InputManager input;
    input.beginFrame();
    input.handleEvent(WindowEvent::MousePressed{MouseButton::Right});
    const GameplayIntent intent = bindings.poll(input);
    REQUIRE(intent.control.attack.has_value());
    CHECK_FALSE(intent.control.attack->slot.has_value());
    input.beginFrame();
    CHECK_FALSE(bindings.poll(input).control.attack.has_value());
}

TEST_CASE("GameplayBindings: an attack fires on the press, not while the key is held")
{
    const KeyBindings<GameplayIntent> bindings = GameplayBindings::makeDefault();
    InputManager input;
    input.beginFrame();
    input.handleEvent(WindowEvent::KeyPressed{Key::Num1});
    CHECK(bindings.poll(input).control.attack.has_value());
    input.beginFrame(); // still held
    CHECK_FALSE(bindings.poll(input).control.attack.has_value());
}

TEST_CASE("GameplayBindings: a move slot can be bound to another key")
{
    KeyBindings<GameplayIntent> bindings = GameplayBindings::makeDefault();
    bindings.bind(Key::Q, std::make_shared<AttackCommand>(2), TriggerMode::Press);
    bindings.bind(Key::Num1, std::make_shared<JumpCommand>(), TriggerMode::Press); // 1 no longer attacks
    InputManager input;
    input.beginFrame();
    input.handleEvent(WindowEvent::KeyPressed{Key::Q});
    const GameplayIntent q = bindings.poll(input);
    REQUIRE(q.control.attack.has_value());
    CHECK(q.control.attack->slot == 2);

    input.beginFrame();
    input.handleEvent(WindowEvent::KeyPressed{Key::Num1});
    const GameplayIntent one = bindings.poll(input);
    CHECK_FALSE(one.control.attack.has_value());
    CHECK(one.control.jump);
}

} // namespace pokemon_rpg
