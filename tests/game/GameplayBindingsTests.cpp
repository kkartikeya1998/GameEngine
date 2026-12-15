// GameplayBindings: the default gameplay keymap fills GameplayIntent (S25, D35).

#include <doctest/doctest.h>

#include <initializer_list>
#include <memory>

#include "engine/input/InputManager.h"
#include "game/state/GameplayBindings.h"
#include "game/state/GameplayCommands.h"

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
    CHECK(intent.control.sprinting);
    CHECK(intent.control.jumpRequested);
    CHECK(intent.control.interactRequested);
    CHECK_FALSE(intent.openPause);

    const GameplayIntent arrows = pollWith({Key::Down, Key::Left});
    CHECK(arrows.control.move == Vec2f{-1.f, 1.f});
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

TEST_CASE("GameplayBindings: F6 starts a debug battle only in Debug builds")
{
    const GameplayIntent intent = pollWith({Key::F6});
#ifdef ENGINE_DEBUG
    CHECK(intent.debugBattle);
#else
    CHECK_FALSE(intent.debugBattle);
#endif
    CHECK_FALSE(intent.cycleDebugMap);
    CHECK_FALSE(pollWith({}).debugBattle);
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
