#include "game/state/GameplayBindings.h"

#include <memory>

#include "game/state/GameplayCommands.h"

KeyBindings<GameplayIntent> GameplayBindings::makeDefault()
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
    bindings.bind(Key::E, std::make_shared<InteractCommand>(), TriggerMode::Press);
    bindings.bind(Key::Escape, std::make_shared<OpenPauseCommand>(), TriggerMode::Press);
    bindings.bind(Key::I, std::make_shared<OpenInventoryCommand>(), TriggerMode::Press);
#ifdef ENGINE_DEBUG
    bindings.bind(Key::F5, std::make_shared<CycleDebugMapCommand>(), TriggerMode::Press);
    bindings.bind(Key::F6, std::make_shared<DebugBattleCommand>(), TriggerMode::Press); // B07: see the health bars; removed in B12
#endif

    return bindings;
}
