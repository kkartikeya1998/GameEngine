// GameplayBindings: the default keymaps (exploration, battle, debug) fill GameplayIntent (S25, D35).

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
    GameplayIntent pollWith(const KeyBindings<GameplayIntent> &bindings, std::initializer_list<Key> keys)
    {
        InputManager input;
        input.beginFrame();
        for (Key key : keys)
            input.handleEvent(WindowEvent::KeyPressed{key});
        return bindings.poll(input);
    }
}

TEST_CASE("GameplayBindings: Escape opens pause and I opens the inventory")
{
    const GameplayIntent escape = pollWith(GameplayBindings::makeExploration(), {Key::Escape});
    CHECK(escape.openPause);
    CHECK_FALSE(escape.openInventory);

    const GameplayIntent inventory = pollWith(GameplayBindings::makeExploration(), {Key::I});
    CHECK(inventory.openInventory);
    CHECK_FALSE(inventory.openPause);

    const GameplayIntent none = pollWith(GameplayBindings::makeExploration(), {});
    CHECK_FALSE(none.openPause);
    CHECK_FALSE(none.openInventory);
    CHECK_FALSE(none.cycleDebugMap);
}

TEST_CASE("GameplayBindings: movement, sprint, jump and interact fill the control intent")
{
    const GameplayIntent intent = pollWith(GameplayBindings::makeExploration(), {Key::W, Key::D, Key::LShift, Key::Space, Key::E});
    CHECK(intent.control.move == Vec2f{1.f, -1.f});
    CHECK(intent.control.sprint);
    CHECK(intent.control.jump);
    CHECK(intent.control.interact);
    CHECK_FALSE(intent.openPause);

    const GameplayIntent arrows = pollWith(GameplayBindings::makeExploration(), {Key::Down, Key::Left});
    CHECK(arrows.control.move == Vec2f{-1.f, 1.f});
}

TEST_CASE("GameplayBindings: exploration and battle share movement, sprint, jump, the throw and the menus")
{
    for (const KeyBindings<GameplayIntent> &bindings :
         {GameplayBindings::makeExploration(), GameplayBindings::makeBattle()})
    {
        const GameplayIntent intent = pollWith(bindings, {Key::W, Key::D, Key::LShift, Key::Space});
        CHECK(intent.control.move == Vec2f{1.f, -1.f});
        CHECK(intent.control.sprint);
        CHECK(intent.control.jump);
        CHECK(pollWith(bindings, {Key::Down, Key::Left}).control.move == Vec2f{-1.f, 1.f});
        CHECK(pollWith(bindings, {Key::Escape}).openPause);
        CHECK(pollWith(bindings, {Key::I}).openInventory);
        CHECK(pollWith(bindings, {Key::P}).control.throwBall.has_value());
        CHECK_FALSE(intent.control.throwBall.has_value());
    }
}

TEST_CASE("GameplayBindings: exploration has no attack, a battle no interact and no team screen, and neither a debug key")
{
    const KeyBindings<GameplayIntent> exploration = GameplayBindings::makeExploration();
    const KeyBindings<GameplayIntent> battle = GameplayBindings::makeBattle();
    for (Key key : {Key::Num1, Key::Num2, Key::Num3, Key::Num4})
        CHECK_FALSE(pollWith(exploration, {key}).control.attack.has_value());
    InputManager click;
    click.beginFrame();
    click.handleEvent(WindowEvent::MousePressed{MouseButton::Right});
    CHECK_FALSE(exploration.poll(click).control.attack.has_value());

    CHECK(pollWith(exploration, {Key::E}).control.interact);
    CHECK_FALSE(pollWith(battle, {Key::E}).control.interact);
    CHECK(pollWith(exploration, {Key::T}).openTeam);
    CHECK_FALSE(pollWith(battle, {Key::T}).openTeam);

    for (const KeyBindings<GameplayIntent> &bindings : {exploration, battle})
    {
        const GameplayIntent intent = pollWith(bindings, {Key::F5, Key::F7, Key::F8, Key::F9, Key::F10});
        CHECK_FALSE(intent.cycleDebugMap);
        CHECK_FALSE(intent.debugLevelUp);
        CHECK_FALSE(intent.debugTeachMoves);
        CHECK_FALSE(intent.debugAddPokemon);
        CHECK_FALSE(intent.debugNextLeader);
    }
}

TEST_CASE("GameplayBindings: the debug map has no controls and no menus")
{
    const GameplayIntent intent = pollWith(GameplayBindings::makeDebug(), {Key::W, Key::LShift, Key::Space, Key::E,
                                                                           Key::Num1, Key::Escape, Key::I});
    CHECK(intent.control.move == Vec2f{0.f, 0.f});
    CHECK_FALSE(intent.control.sprint);
    CHECK_FALSE(intent.control.jump);
    CHECK_FALSE(intent.control.interact);
    CHECK_FALSE(intent.control.attack.has_value());
    CHECK_FALSE(intent.openPause);
    CHECK_FALSE(intent.openInventory);
}

TEST_CASE("GameplayBindings: holding Space requests one jump, in the frame it goes down")
{
    const KeyBindings<GameplayIntent> bindings = GameplayBindings::makeExploration();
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
    const GameplayIntent intent = pollWith(GameplayBindings::makeDebug(), {Key::F5});
#ifdef ENGINE_DEBUG
    CHECK(intent.cycleDebugMap);
#else
    CHECK_FALSE(intent.cycleDebugMap);
#endif
}

TEST_CASE("GameplayBindings: F7 levels the player up only in Debug builds")
{
    const GameplayIntent intent = pollWith(GameplayBindings::makeDebug(), {Key::F7});
#ifdef ENGINE_DEBUG
    CHECK(intent.debugLevelUp);
#else
    CHECK_FALSE(intent.debugLevelUp);
#endif
    CHECK_FALSE(pollWith(GameplayBindings::makeDebug(), {}).debugLevelUp);
}

TEST_CASE("GameplayBindings: F8 teaches the player the projectile moves only in Debug builds")
{
    const GameplayIntent intent = pollWith(GameplayBindings::makeDebug(), {Key::F8});
#ifdef ENGINE_DEBUG
    CHECK(intent.debugTeachMoves);
#else
    CHECK_FALSE(intent.debugTeachMoves);
#endif
    CHECK_FALSE(pollWith(GameplayBindings::makeDebug(), {}).debugTeachMoves);
}

TEST_CASE("GameplayBindings: F9 adds to the team and F10 changes who leads only in Debug builds")
{
    const GameplayIntent add = pollWith(GameplayBindings::makeDebug(), {Key::F9});
    const GameplayIntent lead = pollWith(GameplayBindings::makeDebug(), {Key::F10});
#ifdef ENGINE_DEBUG
    CHECK(add.debugAddPokemon);
    CHECK(lead.debugNextLeader);
#else
    CHECK_FALSE(add.debugAddPokemon);
    CHECK_FALSE(lead.debugNextLeader);
#endif
    CHECK_FALSE(add.debugNextLeader);
    CHECK_FALSE(lead.debugAddPokemon);
}

TEST_CASE("GameplayBindings: F6 is bound to nothing")
{
    const GameplayIntent intent = pollWith(GameplayBindings::makeExploration(), {Key::F6});
    CHECK_FALSE(intent.cycleDebugMap);
    CHECK_FALSE(intent.openPause);
    CHECK_FALSE(intent.openInventory);
    CHECK_FALSE(intent.control.attack.has_value());
    CHECK_FALSE(intent.control.interact);
}

TEST_CASE("GameplayBindings: pause can be bound to another key")
{
    KeyBindings<GameplayIntent> bindings = GameplayBindings::makeExploration();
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
        const GameplayIntent intent = pollWith(GameplayBindings::makeBattle(), {keys[slot]});
        REQUIRE(intent.control.attack.has_value());
        CHECK(intent.control.attack->slot == slot);
    }
    CHECK_FALSE(pollWith(GameplayBindings::makeBattle(), {}).control.attack.has_value());
    CHECK_FALSE(pollWith(GameplayBindings::makeBattle(), {Key::Num5}).control.attack.has_value());
}

TEST_CASE("GameplayBindings: a right click asks for the last used move, once")
{
    const KeyBindings<GameplayIntent> bindings = GameplayBindings::makeBattle();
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
    const KeyBindings<GameplayIntent> bindings = GameplayBindings::makeBattle();
    InputManager input;
    input.beginFrame();
    input.handleEvent(WindowEvent::KeyPressed{Key::Num1});
    CHECK(bindings.poll(input).control.attack.has_value());
    input.beginFrame(); // still held
    CHECK_FALSE(bindings.poll(input).control.attack.has_value());
}

TEST_CASE("GameplayBindings: a move slot can be bound to another key")
{
    KeyBindings<GameplayIntent> bindings = GameplayBindings::makeBattle();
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
