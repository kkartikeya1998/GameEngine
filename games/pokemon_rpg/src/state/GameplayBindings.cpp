#include "pokemon_rpg/state/GameplayBindings.h"

#include <array>
#include <cstddef>
#include <memory>

#include "pokemon_rpg/domain/party/PartyService.h"
#include "pokemon_rpg/state/GameplayCommands.h"

namespace pokemon_rpg
{
using engine::Key;
using engine::KeyBindings;
using engine::MouseButton;
using engine::TriggerMode;
using engine::Vec2f;

namespace
{
    // What exploration and a battle have in common.
    KeyBindings<GameplayIntent> makeShared()
    {
        KeyBindings<GameplayIntent> bindings;

        auto up = std::make_shared<MoveCommand>(Vec2f{0.f, -1.f});
        auto down = std::make_shared<MoveCommand>(Vec2f{0.f, 1.f});
        auto left = std::make_shared<MoveCommand>(Vec2f{-1.f, 0.f});
        auto right = std::make_shared<MoveCommand>(Vec2f{1.f, 0.f});

        bindings.bind(Key::W, up);
        bindings.bind(Key::Up, up);
        bindings.bind(Key::S, down);
        bindings.bind(Key::Down, down);
        bindings.bind(Key::A, left);
        bindings.bind(Key::Left, left);
        bindings.bind(Key::D, right);
        bindings.bind(Key::Right, right);
        bindings.bind(Key::LShift, std::make_shared<SprintCommand>());
        bindings.bind(Key::Space, std::make_shared<JumpCommand>(), TriggerMode::Press);
        bindings.bind(Key::P, std::make_shared<ThrowBallCommand>(), TriggerMode::Press);
        bindings.bind(Key::Escape, std::make_shared<OpenPauseCommand>(), TriggerMode::Press);
        bindings.bind(Key::I, std::make_shared<OpenInventoryCommand>(), TriggerMode::Press);
        return bindings;
    }
}

KeyBindings<GameplayIntent> GameplayBindings::makeExploration()
{
    KeyBindings<GameplayIntent> bindings = makeShared();
    auto interact = std::make_shared<InteractCommand>();
    bindings.bind(Key::E, interact, TriggerMode::Press);
    bindings.bind(MouseButton::Left, interact, TriggerMode::Press);
    bindings.bind(Key::T, std::make_shared<OpenTeamCommand>(), TriggerMode::Press);
    return bindings;
}

KeyBindings<GameplayIntent> GameplayBindings::makeBattle()
{
    KeyBindings<GameplayIntent> bindings = makeShared();
    // The move slots 0–3 (D55, D233).
    bindings.bind(MouseButton::Left, std::make_shared<AttackCommand>(0), TriggerMode::Press);
    bindings.bind(MouseButton::Right, std::make_shared<AttackCommand>(1), TriggerMode::Press);
    bindings.bind(Key::E, std::make_shared<AttackCommand>(2), TriggerMode::Press);
    bindings.bind(Key::Q, std::make_shared<AttackCommand>(3), TriggerMode::Press);
    // 1–6: the places of the team, 1 being who led as the battle began (D233).
    constexpr std::array kTeamKeys{Key::Num1, Key::Num2, Key::Num3, Key::Num4, Key::Num5, Key::Num6};
    static_assert(kTeamKeys.size() == PartyService::kMaxSize);
    for (std::size_t place = 0; place < kTeamKeys.size(); ++place)
        bindings.bind(kTeamKeys[place], std::make_shared<SwitchPokemonCommand>(place), TriggerMode::Press);
    return bindings;
}

KeyBindings<GameplayIntent> GameplayBindings::makeDebug()
{
    KeyBindings<GameplayIntent> bindings;
#ifdef ENGINE_DEBUG
    bindings.bind(Key::F5, std::make_shared<CycleDebugMapCommand>(), TriggerMode::Press);
    bindings.bind(Key::F7, std::make_shared<DebugLevelUpCommand>(), TriggerMode::Press);
    bindings.bind(Key::F8, std::make_shared<DebugTeachMovesCommand>(), TriggerMode::Press);
    bindings.bind(Key::F9, std::make_shared<DebugAddPokemonCommand>(), TriggerMode::Press);
    bindings.bind(Key::F10, std::make_shared<DebugNextLeaderCommand>(), TriggerMode::Press);
#endif
    return bindings;
}

} // namespace pokemon_rpg
